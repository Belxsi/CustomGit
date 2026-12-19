#pragma once

#include "Types.h"

class ServerHandler {
 public:
  static Result ProcessRequest(const DataBlock& db);
};
