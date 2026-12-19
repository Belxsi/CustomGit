#pragma once

#include <map>
#include <string>

// Разобранная команда: "/" - имя команды, "-ключ" - значения аргументов.
struct DataBlock {
  std::map<std::string, std::string> m_params;
  bool error = false;
};

// Ответ на команду.
struct Result {
  std::string message;
  bool error = false;
  bool quit = false;
  std::string payload;
};
