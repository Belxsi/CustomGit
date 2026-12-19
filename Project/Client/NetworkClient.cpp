#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "NetworkClient.h"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <string>

#include "Logger.h"
#include "Network.h"

#pragma comment(lib, "ws2_32.lib")

namespace {

constexpr char kServerAddress[] = "127.0.0.1";
constexpr unsigned short kServerPort = 8080;

Result Fail(const std::string& message) {
  logger::Error(message + " (код " + std::to_string(WSAGetLastError()) + ")");
  return {message, true, false};
}

Result Exchange(SOCKET sock, const DataBlock& db) {
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  inet_pton(AF_INET, kServerAddress, &addr.sin_addr);
  addr.sin_port = htons(kServerPort);

  if (connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) ==
      SOCKET_ERROR) {
    return Fail("Не удалось подключиться к серверу. Запущен ли он?");
  }
  logger::Info("Подключение к серверу установлено");

  if (!network::SendFrame(sock, Protocol::serialize(db))) {
    return Fail("Ошибка сети при отправке данных");
  }
  std::string reply;
  if (!network::RecvFrame(sock, &reply)) {
    return Fail("Ошибка сети при получении ответа");
  }
  return Protocol::deserializeResult(reply);
}

}  // namespace

Result NetworkClient::SendToServer(const DataBlock& db) {
  const SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (sock == INVALID_SOCKET) return Fail("Ошибка создания сокета");

  // Protocol бросает исключения, сокет нужно закрыть и в этом случае.
  try {
    const Result result = Exchange(sock, db);
    closesocket(sock);
    return result;
  } catch (...) {
    closesocket(sock);
    throw;
  }
}
