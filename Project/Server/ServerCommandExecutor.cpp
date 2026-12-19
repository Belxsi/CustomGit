#include "ServerCore.h"
#include <iostream>
#include <chrono>
#include <sstream>

ServerCommandExecutor::ServerCommandExecutor(ServerDatabase& db) : m_db(db) {}

void ServerCommandExecutor::logMessage(int priority, const std::string& msg) {
    syslog(priority, "%s", msg.c_str());
    std::cout << "[SERVER LOG] " << msg << std::endl;
}

template <typename T>
T extractParam(DataBlock& block, const std::string& key) {
    auto it = block.m_params.find(key);
    if (it == block.m_params.end()) {
        throw std::invalid_argument("Missing required parameter: " + key);
    }
    return std::any_cast<T>(it->second);
}

Result ServerCommandExecutor::execute(DataBlock& block) {
    if (block.error) {
        return Result{"Ошибка разбора блока данных на сервере", true};
    }
    auto cmdIt = block.m_params.find("/");
    if (cmdIt == block.m_params.end()) {
        return Result{"Не указана команда", true};
    }
    std::string cmd = std::any_cast<std::string>(cmdIt->second);

    try {
        if (cmd == "init_repo") {
            return handleInitRepo(block);
        } else if (cmd == "commit") {
            return handleCommit(block);
        } else if (cmd == "load_repo") {
            return handleLoadRepo(block);
        } else {
            logMessage(LOG_WARNING, "Unknown command received: " + cmd);
            return Result{"Неизвестная серверная команда: " + cmd, true};
        }
    } catch (const std::exception& ex) {
        logMessage(LOG_ERR, std::string("Command execution error: ") + ex.what());
        return Result{std::string("Ошибка выполнения: ") + ex.what(), true};
    }
}

Result ServerCommandExecutor::handleInitRepo(DataBlock& block) {
    std::string repoName = extractParam<std::string>(block, "-s_name");
    if (m_db.repositoryExists(repoName)) {
        return Result{"Репозиторий уже существует: " + repoName, true};
    }
    RepositoryData repo;
    repo.repoName = repoName;
    repo.ownerPath = "/";
    if (!m_db.saveRepository(repo)) {
        return Result{"Не удалось сохранить репозиторий на сервере", true};
    }
    logMessage(LOG_INFO, "Initialized repository: " + repoName);
    return Result{"Репозиторий '" + repoName + "' успешно создан на сервере.", false};
}

Result ServerCommandExecutor::handleCommit(DataBlock& block) {
    std::string repoName = extractParam<std::string>(block, "-s_repo");
    std::string author = extractParam<std::string>(block, "-s_author");
    std::string message = extractParam<std::string>(block, "-s_msg");

    CommitSnapshot commit;
    auto now = std::chrono::system_clock::now();
    auto epoch = std::chrono::duration_cast<std::chrono::seconds>(
                     now.time_since_epoch()).count();
    commit.commitId = repoName + "_" + std::to_string(epoch);
    commit.author = author;
    commit.timestamp = std::to_string(epoch);
    commit.files["README.md"] = message;

    if (!m_db.appendCommit(repoName, commit)) {
        return Result{"Репозиторий не найден или ошибка записи коммита", true};
    }
    logMessage(LOG_INFO, "Commit " + commit.commitId + " added to " + repoName);
    return Result{"Коммит " + commit.commitId + " успешно зафиксирован.", false};
}

Result ServerCommandExecutor::handleLoadRepo(DataBlock& block) {
    std::string repoName = extractParam<std::string>(block, "-s_name");
    RepositoryData repo;
    if (!m_db.loadRepository(repoName, repo)) {
        return Result{"Репозиторий не найден: " + repoName, true};
    }
    std::ostringstream oss;
    oss << "Загружен репозиторий '" << repoName
        << "'. Коммитов: " << repo.commits.size();
    return Result{oss.str(), false};
}