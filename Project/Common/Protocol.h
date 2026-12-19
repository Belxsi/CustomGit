#pragma once

#include <string>

#include "Types.h"

// Перевод структур в Protobuf и обратно. Бросает std::runtime_error.
class Protocol {
 public:
  static std::string serialize(const DataBlock& db);
  static std::string serialize(const Result& result);
  static DataBlock deserializeDataBlock(const std::string& data);
  static Result deserializeResult(const std::string& data);
};
