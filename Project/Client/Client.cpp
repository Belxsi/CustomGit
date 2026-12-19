#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "Client.h"

#include <windows.h>
#include <winsock2.h>

#include <iostream>
#include <string>

#include "CommandManager.h"
#include "Logger.h"

void Client::headLoop() {
  printBanner();
  std::cout << "Введите /help, чтобы увидеть список команд...\n";
  std::string line;
  while (std::getline(std::cin, line)) {
    if (line.empty()) continue;

    auto datablock = CommandManager::stringToDataBlock(line);
    if (datablock.error) {
      std::cout << "Не удалось разобрать команду. Список команд: /help\n";
      continue;
    }

    const Result result = CommandManager::executorCommands(datablock);
    if (!result.message.empty()) {
      std::cout << (result.error ? "[ошибка] " : "") << result.message << "\n";
    }
    if (result.quit) break;
  }
}

void Client::printBanner() {
  std::cout << "CustomGit - система контроля версий\n"
            << "----------------------------------------\n";
}

int main() {
  SetConsoleCP(CP_UTF8);
  SetConsoleOutputCP(CP_UTF8);
  // Пользователь видит только ответы программы, лог идет в файл и журнал
  // Windows.
  logger::Init("client.log", logger::Level::kOff);
  logger::EnableEventLog("CustomGitClient");

  WSADATA wsa;
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
    std::cerr << "Ошибка инициализации WinSock!\n";
    logger::Error("WSAStartup не выполнен");
    return 1;
  }

  logger::Info("Клиент запущен");
  Client::headLoop();
  logger::Info("Клиент завершен");

  WSACleanup();
  return 0;
}
