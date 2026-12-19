#include "Network.h"

#include <cstddef>

#include "Logger.h"

#pragma comment(lib, "ws2_32.lib")

namespace network {
namespace {

// send/recv могут передать меньше, чем просили, поэтому нужны циклы.
bool SendAll(SOCKET sock, const char* data, std::size_t size) {
  std::size_t sent = 0;
  while (sent < size) {
    const int n = send(sock, data + sent, static_cast<int>(size - sent), 0);
    if (n <= 0) {
      logger::Error("send: код ошибки " + std::to_string(WSAGetLastError()));
      return false;
    }
    sent += static_cast<std::size_t>(n);
  }
  return true;
}

bool RecvAll(SOCKET sock, char* data, std::size_t size) {
  std::size_t received = 0;
  while (received < size) {
    const int n =
        recv(sock, data + received, static_cast<int>(size - received), 0);
    if (n == 0) return false;  // Собеседник закрыл соединение.
    if (n < 0) {
      logger::Error("recv: код ошибки " + std::to_string(WSAGetLastError()));
      return false;
    }
    received += static_cast<std::size_t>(n);
  }
  return true;
}

}  // namespace

bool SendFrame(SOCKET sock, const std::string& data) {
  if (data.size() > kMaxFrameSize) {
    logger::Error("Сообщение больше лимита 100 МБ: " +
                  std::to_string(data.size()) + " байт");
    return false;
  }
  const std::uint32_t size = htonl(static_cast<std::uint32_t>(data.size()));
  if (!SendAll(sock, reinterpret_cast<const char*>(&size), sizeof(size)) ||
      !SendAll(sock, data.data(), data.size())) {
    return false;
  }
  logger::Info("Отправлено байт: " + std::to_string(data.size()));
  return true;
}

bool RecvFrame(SOCKET sock, std::string* data) {
  std::uint32_t size = 0;
  if (!RecvAll(sock, reinterpret_cast<char*>(&size), sizeof(size))) {
    return false;
  }
  size = ntohl(size);
  if (size > kMaxFrameSize) {
    logger::Error("Входящее сообщение больше лимита: " + std::to_string(size) +
                  " байт");
    return false;
  }
  data->resize(size);
  if (!RecvAll(sock, data->data(), size)) {
    logger::Warning("Сообщение получено не полностью");
    return false;
  }
  logger::Info("Получено байт: " + std::to_string(size));
  return true;
}

}  // namespace network
