#pragma once

#include <string>
#include <vector>

struct RepoConfig {
  std::string alias;
  std::string remoteName;
  std::string path;
};

// Список локальных клонов в local_repos.json.
class ConfigManager {
 public:
  static std::vector<RepoConfig> LoadRepos();
  static void SaveRepo(const std::string& alias, const std::string& remoteName,
                       const std::string& path);
  static void ClearAll();

 private:
  static const std::string CONFIG_FILE;
};
