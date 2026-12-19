#include "ConfigManager.h"

#include <fstream>
#include <nlohmann/json.hpp>

#include "Logger.h"

const std::string ConfigManager::CONFIG_FILE = "local_repos.json";

std::vector<RepoConfig> ConfigManager::LoadRepos() {
  std::vector<RepoConfig> repos;
  std::ifstream file(CONFIG_FILE);
  if (!file.is_open() || file.peek() == std::ifstream::traits_type::eof()) {
    return repos;
  }

  try {
    nlohmann::json j;
    file >> j;
    if (j.contains("clones")) {
      for (const auto& item : j["clones"]) {
        repos.push_back({item.at("alias").get<std::string>(),
                         item.at("remote").get<std::string>(),
                         item.at("path").get<std::string>()});
      }
    }
  } catch (const std::exception& e) {
    logger::Error(std::string("Ошибка чтения " + CONFIG_FILE + ": ") +
                  e.what());
  }
  return repos;
}

void ConfigManager::SaveRepo(const std::string& alias,
                             const std::string& remoteName,
                             const std::string& path) {
  nlohmann::json j;
  std::ifstream input(CONFIG_FILE);
  if (input.is_open()) {
    j = nlohmann::json::parse(input, nullptr, false);
    if (j.is_discarded()) j = nlohmann::json::object();
    input.close();
  }
  if (!j.contains("clones")) j["clones"] = nlohmann::json::array();

  // Если алиас уже есть, обновляем запись.
  bool updated = false;
  for (auto& item : j["clones"]) {
    if (item.at("alias").get<std::string>() == alias) {
      item["remote"] = remoteName;
      item["path"] = path;
      updated = true;
      break;
    }
  }
  if (!updated) {
    j["clones"].push_back(
        {{"alias", alias}, {"remote", remoteName}, {"path", path}});
  }

  std::ofstream output(CONFIG_FILE);
  output << j.dump(4);
  if (!output) logger::Error("Не удалось сохранить " + CONFIG_FILE);
}

void ConfigManager::ClearAll() {
  std::ofstream output(CONFIG_FILE);
  output << "{}";
}
