#include "ServerCore.h"

#include <iostream>
#include <string>
#include <csignal>
#include <atomic>
#include <thread>
#include <chrono>

namespace {
    std::atomic<bool> g_running{true};

    void handleSignal(int signum) {
        if (signum == SIGINT || signum == SIGTERM) {
            g_running.store(false);
            syslog(LOG_INFO, "Received termination signal %d, shutting down...", signum);
        }
    }

    void printUsage(const char* progName) {
        std::cout << "Usage: " << progName << " [options]\n"
                  << "  -p, --port <port>   TCP port to listen (default: 8080)\n"
                  << "  -d, --dir  <path>   Directory for repository storage (default: ./customgit_storage)\n"
                  << "  -h, --help          Show this help message\n";
    }
}

int main(int argc, char* argv[]) {
    uint16_t port = 8080;
    std::string storageDir = "./customgit_storage";

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if ((arg == "-p" || arg == "--port") && i + 1 < argc) {
            int parsedPort = std::stoi(argv[++i]);
            if (parsedPort > 0 && parsedPort <= 65535) {
                port = static_cast<uint16_t>(parsedPort);
            } else {
                std::cerr << "Invalid port value: " << parsedPort << std::endl;
                return 1;
            }
        } else if ((arg == "-d" || arg == "--dir") && i + 1 < argc) {
            storageDir = argv[++i];
        } else if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << std::endl;
            printUsage(argv[0]);
            return 1;
        }
    }

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    openlog("CustomGitServer", LOG_PID | LOG_CONS, LOG_USER);
    syslog(LOG_INFO, "Starting CustomGit Server on port %u, storage: %s",
           port, storageDir.c_str());

    ServerDatabase db(storageDir);
    ServerCommandExecutor executor(db);
    ServerListener listener(port, executor);

    // 4. Запуск сетевого слушателя в рабочем потоке
    std::thread serverThread([&listener]() {
        if (!listener.start()) {
            syslog(LOG_ERR, "ServerListener failed to start");
            g_running.store(false);
        }
    });

    while (g_running.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    listener.stop();
    if (serverThread.joinable()) {
        serverThread.join();
    }

    syslog(LOG_INFO, "CustomGit Server stopped gracefully");
    closelog();
    return 0;
}