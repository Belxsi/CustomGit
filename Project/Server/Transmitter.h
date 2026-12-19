#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>

#include <cstdint>

#include "Protocol.h"

class Transmitter {
 public:
  Transmitter() = default;
  ~Transmitter();
  Transmitter(const Transmitter&) = delete;
  Transmitter& operator=(const Transmitter&) = delete;

  // Создает слушающий сокет на порту port.
  Result Init(std::uint16_t port);

  // Принимает клиентов по одному и обслуживает их.
  void Listener();

 private:
  void handleClient(SOCKET clientSocket);

  SOCKET srv = INVALID_SOCKET;
};
