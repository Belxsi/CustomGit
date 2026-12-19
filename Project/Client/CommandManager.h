#pragma once

#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "ConfigManager.h"
#include "Types.h"

class CommandManager {
 public:
  // first - подсказка по аргументам, second - обработчик.
  using CommandHandler =
      std::pair<std::string, std::function<Result(DataBlock&)>>;

  static DataBlock stringToDataBlock(std::string s);
  static Result executorCommands(DataBlock& datablock);

 private:
  static constexpr char quote = '"';

  static void initCommands();
  static std::string get_param(const std::string& key, const DataBlock& db);

  static bool initedCommand;
  static std::map<std::string, CommandHandler> handlers;
  static std::string activeAlias;
  static std::string activeRemoteName;
  static std::string activeLocalPath;
  static std::vector<RepoConfig> localClones;
};
