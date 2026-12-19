#include "ServerHandler.h"

#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <vector>

#include "Logger.h"

using json = nlohmann::json;

namespace {

const std::string DB_FILE = "server_db.json";

const std::string base64_chars =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64_encode(const std::string& in) {
  std::string out;
  int val = 0, valb = -6;
  for (unsigned char c : in) {
    val = (val << 8) + c;
    valb += 8;
    while (valb >= 0) {
      out.push_back(base64_chars[(val >> valb) & 0x3F]);
      valb -= 6;
    }
  }
  if (valb > -6) out.push_back(base64_chars[((val << 8) >> (valb + 8)) & 0x3F]);
  while (out.size() % 4) out.push_back('=');
  return out;
}

std::string base64_decode(const std::string& in) {
  std::string out;
  std::vector<int> T(256, -1);
  for (int i = 0; i < 64; i++) T[base64_chars[i]] = i;
  int val = 0, valb = -8;
  for (unsigned char c : in) {
    if (T[c] == -1) break;
    val = (val << 6) + T[c];
    valb += 6;
    if (valb >= 0) {
      out.push_back(char((val >> valb) & 0xFF));
      valb -= 8;
    }
  }
  return out;
}

// Отсутствующая база - это пустая база. Поврежденную не трогаем, иначе
// следующее сохранение затрет все репозитории.
json loadDB() {
  if (!std::filesystem::exists(DB_FILE)) return json::object();
  std::ifstream file(DB_FILE);
  json j = json::parse(file, nullptr, false);
  if (!file.is_open() || j.is_discarded()) {
    throw std::runtime_error("База " + DB_FILE + " повреждена или недоступна");
  }
  return j;
}

void saveDB(const json& j) {
  std::ofstream file(DB_FILE);
  file << j.dump(4);
  file.close();
  if (!file) throw std::runtime_error("Не удалось сохранить " + DB_FILE);
}

Result Fail(const std::string& message) { return {message, true, false, ""}; }

Result Ok(const std::string& message, const std::string& payload = "") {
  return {message, false, false, payload};
}

bool HasParams(const DataBlock& db, std::initializer_list<const char*> keys) {
  for (const char* key : keys) {
    if (!db.m_params.count(key)) {
      logger::Warning(std::string("В запросе нет параметра ") + key);
      return false;
    }
  }
  return true;
}

Result CreateRepo(const DataBlock& db, json& j) {
  if (!HasParams(db, {"-name"})) return Fail("Не указано имя репозитория");
  const std::string name = db.m_params.at("-name");
  if (j["repos"].contains(name)) {
    return Fail("Репозиторий уже существует!");
  }
  j["repos"][name] = {{"history", json::array()}, {"commits", json::object()}};
  saveDB(j);
  logger::Info("Создан репозиторий: " + name);
  return Ok("Репозиторий '" + name + "' успешно создан");
}

Result ListRepos(json& j) {
  std::string list = "Список репозиториев:\n";
  for (const auto& repo : j["repos"].items()) {
    list += "- " + repo.key() + "\n";
  }
  return Ok(list);
}

Result ListCommits(const DataBlock& db, json& j) {
  if (!HasParams(db, {"-name"})) return Fail("Не указано имя репозитория");
  const std::string name = db.m_params.at("-name");
  if (!j["repos"].contains(name)) return Fail("Репозиторий не найден");

  std::string list = "Коммиты '" + name + "':\n";
  for (const auto& commit : j["repos"][name]["history"]) {
    list += "- " + commit.get<std::string>() + "\n";
  }
  return Ok(list);
}

// Общая часть clone и rollback: вернуть содержимое коммита.
// Для clone параметр -commit необязателен (берется последний).
Result SendCommit(const DataBlock& db, json& j, bool is_clone) {
  if (!HasParams(db, {"-name"}) || (!is_clone && !HasParams(db, {"-commit"}))) {
    return Fail("В запросе не хватает параметров");
  }
  const std::string name = db.m_params.at("-name");
  if (!j["repos"].contains(name)) return Fail("Репозиторий не найден");
  json& repo = j["repos"][name];

  std::string commit;
  if (db.m_params.count("-commit")) {
    commit = db.m_params.at("-commit");
  } else if (!repo["history"].empty()) {
    commit = repo["history"].back();
  }
  if (commit.empty()) return Fail("Коммиты не найдены");
  if (!repo["commits"].contains(commit)) return Fail("Коммит не найден");

  const std::string payload =
      base64_decode(repo["commits"][commit].get<std::string>());
  logger::Info("Отдается коммит, байт: " + std::to_string(payload.size()));
  return Ok("Получен коммит '" + commit + "'", payload);
}

Result AddCommit(const DataBlock& db, json& j) {
  if (!HasParams(db, {"-name", "-commit_name", "-data"})) {
    return Fail("В запросе не хватает параметров");
  }
  const std::string commit = db.m_params.at("-commit_name");
  const std::string repo_name = db.m_params.at("-name");
  if (!j["repos"].contains(repo_name)) return Fail("Репозиторий не найден");
  json& repo = j["repos"][repo_name];
  if (repo["commits"].contains(commit)) {
    return Fail("Коммит с таким именем уже есть");
  }

  const std::string& payload = db.m_params.at("-data");
  repo["commits"][commit] = base64_encode(payload);
  repo["history"].push_back(commit);
  saveDB(j);
  logger::Info("Коммит " + commit +
               " записан, байт: " + std::to_string(payload.size()));
  return Ok("Коммит '" + commit + "' создан");
}

}  // namespace

Result ServerHandler::ProcessRequest(const DataBlock& db) {
  const auto it = db.m_params.find("/");
  if (it == db.m_params.end()) return Fail("Ошибка: нет команды");
  const std::string command = it->second;

  try {
    // Очистка не читает базу, чтобы работать и с поврежденной.
    if (command == "wipe_all") {
      std::filesystem::remove(DB_FILE);
      logger::Warning("База данных удалена");
      return Ok("База данных сервера очищена");
    }

    json j = loadDB();
    if (command == "repos") return CreateRepo(db, j);
    if (command == "replist") return ListRepos(j);
    if (command == "comlist") return ListCommits(db, j);
    if (command == "clone") return SendCommit(db, j, true);
    if (command == "rollback") return SendCommit(db, j, false);
    if (command == "commit") return AddCommit(db, j);
    return Fail("Неизвестная команда");
  } catch (const std::exception& e) {
    logger::Error(std::string("Ошибка работы с базой: ") + e.what());
    return Fail("Ошибка сервера при работе с базой");
  }
}
