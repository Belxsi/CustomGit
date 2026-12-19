#pragma once
#include <string>
#include <map>
#include <vector>
#include <cstdint>
#include <any>
#ifdef _WIN32
    #include <winsock2.h>
#else
    #include <arpa/inet.h>
#endif

struct DataBlock {
    std::map<std::string, std::any> m_params;
    bool error = false;
};

struct Result {
    std::string message;
    bool error = false;
};

struct CommitSnapshot {
    std::string commitId;
    std::string author;
    std::string timestamp;
    std::map<std::string, std::string> files; // путь -> содержимое
};

struct RepositoryData {
    std::string repoName;
    std::string ownerPath;
    std::vector<CommitSnapshot> commits;
};

namespace EndianUtils {
    inline uint32_t toNetwork32(uint32_t hostVal)   { return htonl(hostVal); }
    inline uint32_t fromNetwork32(uint32_t netVal)  { return ntohl(netVal); }
    inline uint16_t toNetwork16(uint16_t hostVal)   { return htons(hostVal); }
    inline uint16_t fromNetwork16(uint16_t netVal)  { return ntohs(netVal); }
}