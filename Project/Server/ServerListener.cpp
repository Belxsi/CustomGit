#include "ServerCore.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <cstring>
#include <iostream>

ServerListener::ServerListener(uint16_t port, ServerCommandExecutor& executor)
    : m_port(port), m_executor(executor) {}

ServerListener::~ServerListener() {
    stop();
}

bool ServerListener::start() {
    m_serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (m_serverSocket < 0) {
        syslog(LOG_ERR, "Cannot create server socket");
        return false;
    }

    int opt = 1;
    setsockopt(m_serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = EndianUtils::toNetwork16(m_port); // Big-Endian порт

    if (bind(m_serverSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        syslog(LOG_ERR, "Bind failed on port %u", m_port);
        return false;
    }

    if (listen(m_serverSocket, 5) < 0) {
        syslog(LOG_ERR, "Listen failed");
        return false;
    }

    m_running = true;
    syslog(LOG_INFO, "CustomGit Server listening on port %u (Big-Endian ready)", m_port);
    std::cout << "Server started on port " << m_port << std::endl;

    while (m_running) {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        int clientSock = accept(m_serverSocket,
                                reinterpret_cast<sockaddr*>(&clientAddr),
                                &clientLen);
        if (clientSock < 0) continue;

        // Приём длины заголовка в сетевом порядке байтов и обратное преобразование
        uint32_t netHeader = 0;
        if (recv(clientSock, &netHeader, sizeof(netHeader), 0) == sizeof(netHeader)) {
            uint32_t payloadLen = EndianUtils::fromNetwork32(netHeader);
            std::string rawCommand(payloadLen, '\0');
            recv(clientSock, rawCommand.data(), payloadLen, 0);

            DataBlock block;
            block.m_params["/"] = rawCommand;
            Result res = m_executor.execute(block);

            uint32_t resLen = EndianUtils::toNetwork32(
                                  static_cast<uint32_t>(res.message.size()));
            send(clientSock, &resLen, sizeof(resLen), 0);
            send(clientSock, res.message.data(), res.message.size(), 0);
        }
        close(clientSock);
    }
    return true;
}

void ServerListener::stop() {
    m_running = false;
    if (m_serverSocket >= 0) {
        close(m_serverSocket);
        m_serverSocket = -1;
    }
    closelog();
}