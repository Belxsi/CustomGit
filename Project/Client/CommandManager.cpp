#include "CommandManager.h"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>

#include "ConfigManager.h"
#include "FileUtils.h"
#include "Logger.h"
#include "NetworkClient.h"
#include "Utilities.h"

namespace fs = std::filesystem;

bool CommandManager::initedCommand = false;
std::map<std::string, CommandManager::CommandHandler> CommandManager::handlers;

std::string CommandManager::activeAlias = "";
std::string CommandManager::activeRemoteName = "";
std::string CommandManager::activeLocalPath = "";
std::vector<RepoConfig> CommandManager::localClones;

namespace {

// Сначала распаковывает во временную папку и только потом заменяет файлы:
// при ошибке распаковки рабочая папка остается нетронутой.
int ReplaceDirectory(const std::string& payload, const std::string& path) {
  fs::path target = fs::path(path).lexically_normal();
  if (!target.has_filename()) target = target.parent_path();
  fs::path temp = target;
  temp += ".rollback_tmp";
  if (fs::exists(temp)) {
    throw std::runtime_error("Уже есть папка " + temp.string() +
                             ", проверьте ее и удалите");
  }

  const int files = FileUtils::UnpackDirectory(payload, temp.string());
  for (const auto& entry : fs::directory_iterator(target)) {
    fs::remove_all(entry.path());
  }
  for (const auto& entry : fs::directory_iterator(temp)) {
    fs::rename(entry.path(), target / entry.path().filename());
  }
  fs::remove(temp);
  return files;
}

}  // namespace

DataBlock CommandManager::stringToDataBlock(std::string s) {
  DataBlock dataBlock;
  std::string key;  // Ключ, для которого ждем значение.
  for (std::string token : Utilities::splitString(s, " ", quote, true)) {
    if (token.empty()) continue;
    if (!key.empty()) {
      dataBlock.m_params[key] = token;
      key.clear();
    } else if (token[0] == '/') {
      dataBlock.m_params["/"] = token.substr(1);
    } else if (token[0] == '-') {
      key = token;
    } else {
      logger::Warning("Разбор: лишний аргумент " + token);
      dataBlock.error = true;
      return dataBlock;
    }
  }
  if (!key.empty()) {
    logger::Warning("Разбор: нет значения для " + key);
    dataBlock.error = true;
  }
  return dataBlock;
}

std::string CommandManager::get_param(const std::string& key,
                                      const DataBlock& db) {
  const auto it = db.m_params.find(key);
  if (it == db.m_params.end()) {
    throw std::runtime_error("не указан параметр " + key);
  }
  return it->second;
}

void CommandManager::initCommands() {
  if (initedCommand) return;
  initedCommand = true;
  localClones = ConfigManager::LoadRepos();

  handlers.emplace(
      "help", CommandHandler{"", [](DataBlock&) {
                               std::cout << "Список команд:\n";
                               for (const auto& [name, handler] : handlers) {
                                 std::cout << "/" << name << " "
                                           << handler.first << "\n";
                               }
                               return Result{};
                             }});

  handlers.emplace("clear", CommandHandler{"", [](DataBlock&) {
                                             std::cout << "\033[2J\033[H"
                                                       << std::flush;
                                             return Result{};
                                           }});

  handlers.emplace("exit", CommandHandler{"", [](DataBlock&) {
                                            return Result{"", false, true};
                                          }});

  handlers.emplace(
      "message", CommandHandler{"-text \"Текст сообщения\"", [](DataBlock& db) {
                                  return Result{get_param("-text", db), false,
                                                false};
                                }});

  handlers.emplace(
      "repos",
      CommandHandler{"-name \"Имя\" -path \"Путь\"", [](DataBlock& db) {
                       const std::string name = get_param("-name", db);
                       const std::string path = get_param("-path", db);

                       DataBlock request;
                       request.m_params["/"] = "repos";
                       request.m_params["-name"] = name;

                       Result result = NetworkClient::SendToServer(request);
                       if (result.error) return result;

                       fs::create_directories(path);
                       activeAlias = name;
                       activeRemoteName = name;
                       activeLocalPath = path;
                       ConfigManager::SaveRepo(activeAlias, activeRemoteName,
                                               activeLocalPath);
                       localClones = ConfigManager::LoadRepos();
                       result.message += "\nСоздана рабочая папка: " + path +
                                         "\nАлиас: " + activeAlias;
                       return result;
                     }});

  handlers.emplace(
      "clone",
      CommandHandler{
          "-name \"Имя на сервере\" -path \"Путь\" [-alias \"Локальное имя\"] "
          "[-commit \"Коммит\"]",
          [](DataBlock& db) {
            const std::string remoteName = get_param("-name", db);
            const std::string path = get_param("-path", db);

            std::string alias = remoteName;
            if (db.m_params.count("-alias")) {
              alias = get_param("-alias", db);
            } else {
              // Подбираем свободный алиас: имя, имя_1, имя_2...
              const auto taken = [](const std::string& candidate) {
                for (const auto& repo : localClones) {
                  if (repo.alias == candidate) return true;
                }
                return false;
              };
              for (int suffix = 1; taken(alias); ++suffix) {
                alias = remoteName + "_" + std::to_string(suffix);
              }
            }

            DataBlock request;
            request.m_params["/"] = "clone";
            request.m_params["-name"] = remoteName;
            if (db.m_params.count("-commit")) {
              request.m_params["-commit"] = get_param("-commit", db);
            }

            Result result = NetworkClient::SendToServer(request);
            if (result.error) return result;

            FileUtils::UnpackDirectory(result.payload, path);
            activeAlias = alias;
            activeRemoteName = remoteName;
            activeLocalPath = path;
            ConfigManager::SaveRepo(activeAlias, activeRemoteName,
                                    activeLocalPath);
            localClones = ConfigManager::LoadRepos();
            result.message += "\nЛокальный клон '" + alias + "' в " + path;
            return result;
          }});

  handlers.emplace(
      "repsel", CommandHandler{
                    "-name \"Локальное имя (alias)\"", [](DataBlock& db) {
                      const std::string alias = get_param("-name", db);
                      for (const auto& repo : localClones) {
                        if (repo.alias != alias) continue;
                        activeAlias = repo.alias;
                        activeRemoteName = repo.remoteName;
                        activeLocalPath = repo.path;
                        return Result{"Выбран: " + activeAlias +
                                          "\nРепозиторий на сервере: " +
                                          activeRemoteName +
                                          "\nПуть: " + activeLocalPath,
                                      false, false};
                      }
                      return Result{"Локальный клон '" + alias + "' не найден!",
                                    true, false};
                    }});

  handlers.emplace(
      "commit", CommandHandler{
                    "-name \"Имя коммита\"", [](DataBlock& db) {
                      if (activeRemoteName.empty()) {
                        return Result{"Сначала выберите репозиторий: /repsel",
                                      true, false};
                      }
                      if (!fs::exists(activeLocalPath)) {
                        return Result{
                            "Папка '" + activeLocalPath + "' не найдена!", true,
                            false};
                      }
                      DataBlock request;
                      request.m_params["/"] = "commit";
                      request.m_params["-name"] = activeRemoteName;
                      request.m_params["-commit_name"] = get_param("-name", db);
                      request.m_params["-data"] =
                          FileUtils::PackDirectory(activeLocalPath);
                      return NetworkClient::SendToServer(request);
                    }});

  handlers.emplace(
      "rollback",
      CommandHandler{
          "-commit \"Имя коммита\"", [](DataBlock& db) {
            if (activeRemoteName.empty()) {
              return Result{"Выберите репозиторий: /repsel", true, false};
            }
            if (!fs::exists(activeLocalPath)) {
              return Result{"Локальная папка не найдена!", true, false};
            }
            DataBlock request;
            request.m_params["/"] = "rollback";
            request.m_params["-name"] = activeRemoteName;
            request.m_params["-commit"] = get_param("-commit", db);

            Result result = NetworkClient::SendToServer(request);
            if (result.error) return result;

            const int files = ReplaceDirectory(result.payload, activeLocalPath);
            result.message =
                "Папка возвращена к коммиту '" + get_param("-commit", db) +
                "'\nВосстановлено файлов: " + std::to_string(files);
            return result;
          }});

  handlers.emplace(
      "comlist", CommandHandler{"", [](DataBlock&) {
                                  if (activeRemoteName.empty()) {
                                    return Result{
                                        "Выберите репозиторий: /repsel", true,
                                        false};
                                  }
                                  DataBlock request;
                                  request.m_params["/"] = "comlist";
                                  request.m_params["-name"] = activeRemoteName;
                                  return NetworkClient::SendToServer(request);
                                }});

  handlers.emplace("replist",
                   CommandHandler{"", [](DataBlock&) {
                                    DataBlock request;
                                    request.m_params["/"] = "replist";
                                    return NetworkClient::SendToServer(request);
                                  }});

  handlers.emplace("locallist",
                   CommandHandler{"", [](DataBlock&) {
                                    if (localClones.empty())
                                      return Result{"Локальных клонов нет.",
                                                    false};
                                    std::string text = "Локальные клоны:\n";
                                    for (const auto& repo : localClones) {
                                      text += "- [" + repo.alias +
                                              "] сервер: " + repo.remoteName +
                                              " | путь: " + repo.path;
                                      if (repo.alias == activeAlias)
                                        text += " (активен)";
                                      text += "\n";
                                    }
                                    return Result{text, false, false};
                                  }});

  handlers.emplace(
      "wipe",
      CommandHandler{
          "", [](DataBlock&) -> Result {
            std::cout
                << "Будут удалены база сервера и все локальные папки клонов.\n"
                << "Для подтверждения введите yes: " << std::flush;
            std::string answer;
            if (!std::getline(std::cin, answer) || answer != "yes") {
              return Result{"Отменено.", false, false};
            }

            DataBlock request;
            request.m_params["/"] = "wipe_all";
            Result result = NetworkClient::SendToServer(request);
            if (result.error) return result;

            for (const auto& repo : localClones) {
              std::error_code error;
              fs::remove_all(repo.path, error);
              if (error) {
                logger::Error("Не удалось удалить " + repo.path);
                result.message += "\nНе удалось удалить: " + repo.path;
              }
            }
            localClones.clear();
            ConfigManager::ClearAll();
            activeAlias.clear();
            activeRemoteName.clear();
            activeLocalPath.clear();
            result.message += "\nЛокальные клоны и настройки удалены.";
            return result;
          }});
}

Result CommandManager::executorCommands(DataBlock& datablock) {
  initCommands();
  const auto it = datablock.m_params.find("/");
  if (it == datablock.m_params.end()) {
    logger::Warning("Ввод без команды");
    return Result{"Не указана команда", true, false};
  }
  const std::string name = it->second;
  if (!handlers.contains(name)) {
    logger::Warning("Неизвестная команда: " + name);
    return Result{"Такой команды не существует!", true, false};
  }
  try {
    logger::Info("Выполняется команда: " + name);
    return handlers[name].second(datablock);
  } catch (const std::exception& e) {
    logger::Error("Ошибка команды " + name + ": " + e.what());
    return Result{std::string("Ошибка выполнения: ") + e.what(), true, false};
  }
}
