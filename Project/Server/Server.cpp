#include "Server.h"

#include <iostream>

#include "Logger.h"
#include "Transmitter.h"
// Windows.h строго после winsock2.h (он подключается в Transmitter.h).
#include <windows.h>

void Server::headLoop() {
  printBanner();

  Transmitter transmitter;
  const Result result = transmitter.Init(8080);
  if (result.error) return;  // Причина уже записана в лог.

  transmitter.Listener();
}

void Server::printBanner() {
  std::cout << "...Сервер CustomGit...\n"
            << "----------------------------------------\n";
}

int main() {
  SetConsoleCP(CP_UTF8);
  SetConsoleOutputCP(CP_UTF8);
  logger::Init("server.log");
  logger::EnableEventLog("CustomGitServer");

  Server::headLoop();

  WSACleanup();
  return 0;
}
