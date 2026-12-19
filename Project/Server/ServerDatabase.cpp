#include "ServerCore.h"
#include <fstream>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;

ServerDatabase::ServerDatabase(const std::string& storageDir)
    : m_storageDir(storageDir) {
    fs::create_directories(m_storageDir);
    openlog("CustomGitServer", LOG_PID | LOG_CONS, LOG_USER);
    syslog(LOG_INFO, "ServerDatabase initialized at %s", m_storageDir.c_str());
}

bool ServerDatabase::saveRepository(const RepositoryData& repo) {
    std::lock_guard<std::mutex> lock(m_dbMutex);
    fs::path repoPath = fs::path(m_storageDir) / (repo.repoName + ".repo");
    std::ofstream out(repoPath, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        syslog(LOG_ERR, "Failed to open repository file for writing: %s", repoPath.c_str());
        return false;
    }

    size_t commitsCount = repo.commits.size();
    out.write(reinterpret_cast<const char*>(&commitsCount), sizeof(commitsCount));
    for (const auto& commit : repo.commits) {
        size_t idLen = commit.commitId.size();
        out.write(reinterpret_cast<const char*>(&idLen), sizeof(idLen));
        out.write(commit.commitId.data(), idLen);

        size_t authorLen = commit.author.size();
        out.write(reinterpret_cast<const char*>(&authorLen), sizeof(authorLen));
        out.write(commit.author.data(), authorLen);

        size_t filesCount = commit.files.size();
        out.write(reinterpret_cast<const char*>(&filesCount), sizeof(filesCount));
        for (const auto& [fname, content] : commit.files) {
            size_t fnLen = fname.size();
            out.write(reinterpret_cast<const char*>(&fnLen), sizeof(fnLen));
            out.write(fname.data(), fnLen);

            size_t cLen = content.size();
            out.write(reinterpret_cast<const char*>(&cLen), sizeof(cLen));
            out.write(content.data(), cLen);
        }
    }
    syslog(LOG_INFO, "Repository '%s' saved with %zu commits",
           repo.repoName.c_str(), commitsCount);
    return true;
}

bool ServerDatabase::loadRepository(const std::string& repoName,
                                    RepositoryData& outRepo) {
    std::lock_guard<std::mutex> lock(m_dbMutex);
    fs::path repoPath = fs::path(m_storageDir) / (repoName + ".repo");
    std::ifstream in(repoPath, std::ios::binary);
    if (!in.is_open()) {
        syslog(LOG_WARNING, "Attempt to load non-existent repository: %s",
               repoName.c_str());
        return false;
    }

    outRepo.repoName = repoName;
    outRepo.commits.clear();

    size_t commitsCount = 0;
    in.read(reinterpret_cast<char*>(&commitsCount), sizeof(commitsCount));
    for (size_t i = 0; i < commitsCount; ++i) {
        CommitSnapshot c;
        size_t idLen = 0;
        in.read(reinterpret_cast<char*>(&idLen), sizeof(idLen));
        c.commitId.resize(idLen);
        in.read(c.commitId.data(), idLen);

        size_t authorLen = 0;
        in.read(reinterpret_cast<char*>(&authorLen), sizeof(authorLen));
        c.author.resize(authorLen);
        in.read(c.author.data(), authorLen);

        size_t filesCount = 0;
        in.read(reinterpret_cast<char*>(&filesCount), sizeof(filesCount));
        for (size_t j = 0; j < filesCount; ++j) {
            size_t fnLen = 0, cLen = 0;
            in.read(reinterpret_cast<char*>(&fnLen), sizeof(fnLen));
            std::string fname(fnLen, '\0');
            in.read(fname.data(), fnLen);

            in.read(reinterpret_cast<char*>(&cLen), sizeof(cLen));
            std::string content(cLen, '\0');
            in.read(content.data(), cLen);
            c.files[fname] = content;
        }
        outRepo.commits.push_back(std::move(c));
    }
    syslog(LOG_INFO, "Repository '%s' loaded successfully", repoName.c_str());
    return true;
}

bool ServerDatabase::appendCommit(const std::string& repoName,
                                  const CommitSnapshot& commit) {
    RepositoryData repo;
    if (loadRepository(repoName, repo)) {
        repo.commits.push_back(commit);
        return saveRepository(repo);
    }
    return false;
}

bool ServerDatabase::repositoryExists(const std::string& repoName) const {
    std::lock_guard<std::mutex> lock(m_dbMutex);
    return fs::exists(fs::path(m_storageDir) / (repoName + ".repo"));
}