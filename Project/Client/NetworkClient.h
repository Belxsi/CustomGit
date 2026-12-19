#pragma once

#include "Protocol.h"

class NetworkClient {
 public:
  // Отправляет один запрос и ждет ответ.
  static Result SendToServer(const DataBlock& db);
};
