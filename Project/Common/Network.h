#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>

#include <cstdint>
#include <string>

// Обмен сообщениями: 4 байта длины (big-endian) + тело.
namespace network {

inline constexpr std::uint32_t kMaxFrameSize = 100 * 1024 * 1024;

bool SendFrame(SOCKET sock, const std::string& data);

// false означает, что соединение закрыто или произошла ошибка.
bool RecvFrame(SOCKET sock, std::string* data);

}  // namespace network
