#include "Transmitter.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

#include <exception>
#include <string>

#include "Logger.h"
#include "Network.h"
#include "Protocol.h"
#include "ServerHandler.h"

#pragma comment(lib, "ws2_32.lib")

namespace {

Result Fail(const std::string& message) {
  logger::Error(message + ", код " + std::to_string(WSAGetLastError()));
  return {message, true};
}

}  // namespace

Result Transmitter::Init(uint16_t port) {
  WSADATA wsa;
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
    return Fail("WinSock не запустился");
  }

  srv = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (srv == INVALID_SOCKET) {
    const Result result = Fail("Ошибка создания сокета");
    WSACleanup();
    return result;
  }

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = INADDR_ANY;
  addr.sin_port = htons(port);

  if (bind(srv, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) ==
          SOCKET_ERROR ||
      listen(srv, SOMAXCONN) == SOCKET_ERROR) {
    const Result result =
        Fail("Не удалось занять порт " + std::to_string(port));
    closesocket(srv);
    srv = INVALID_SOCKET;
    WSACleanup();
    return result;
  }

  logger::Info("Сервер слушает порт " + std::to_string(port));
  return {"Сервер запущен", false};
}

void Transmitter::Listener() {
  while (true) {
    const SOCKET client = accept(srv, nullptr, nullptr);
    if (client == INVALID_SOCKET) {
      const int code = WSAGetLastError();
      logger::Error("accept: код ошибки " + std::to_string(code));
      // Слушающий сокет неисправен: повторять бессмысленно.
      if (code == WSAENOTSOCK || code == WSAEINVAL) return;
      continue;
    }
    logger::Info("Клиент подключен");
    handleClient(client);
    logger::Info("Клиент отключен");
  }
}

Transmitter::~Transmitter() {
  if (srv != INVALID_SOCKET) closesocket(srv);
}

void Transmitter::handleClient(SOCKET clientSocket) {
  std::string buffer;
  while (network::RecvFrame(clientSocket, &buffer)) {
    try {
      const DataBlock request = Protocol::deserializeDataBlock(buffer);
      const auto it = request.m_params.find("/");
      const std::string command =
          it == request.m_params.end() ? "<нет>" : it->second;
      logger::Info("Команда: " + command);

      const Result result = ServerHandler::ProcessRequest(request);
      if (result.error) {
        logger::Warning("Команда " + command + " отклонена: " + result.message);
      } else {
        logger::Info("Команда " + command + " выполнена");
      }

      if (!network::SendFrame(clientSocket, Protocol::serialize(result))) break;
    } catch (const std::exception& e) {
      logger::Error(std::string("Ошибка обработки запроса: ") + e.what());
      break;
    }
  }
  closesocket(clientSocket);
}
