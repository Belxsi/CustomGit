#pragma once

#include "ServerStructures.h"
#include <mutex>
#include <syslog.h>

class ServerDatabase {
public:
    explicit ServerDatabase(const std::string& storageDir);
    ~ServerDatabase() = default;

    bool saveRepository(const RepositoryData& repo);
    bool loadRepository(const std::string& repoName, RepositoryData& outRepo);
    bool appendCommit(const std::string& repoName, const CommitSnapshot& commit);
    bool repositoryExists(const std::string& repoName) const;

private:
    std::string m_storageDir;
    mutable std::mutex m_dbMutex;
};

class ServerCommandExecutor {
public:
    explicit ServerCommandExecutor(ServerDatabase& db);
    Result execute(DataBlock& block);

private:
    ServerDatabase& m_db;
    Result handleInitRepo(DataBlock& block);
    Result handleCommit(DataBlock& block);
    Result handleLoadRepo(DataBlock& block);
    void logMessage(int priority, const std::string& msg);
};

class ServerListener {
public:
    ServerListener(uint16_t port, ServerCommandExecutor& executor);
    ~ServerListener();

    bool start();
    void stop();

private:
    uint16_t m_port;
    int m_serverSocket = -1;
    bool m_running = false;
    ServerCommandExecutor& m_executor;

    bool receiveBlock(int clientSock, DataBlock& outBlock);
    bool sendResult(int clientSock, const Result& res);
};