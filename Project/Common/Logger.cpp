#include "Logger.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <cstdio>
#include <ctime>
#include <fstream>
#include <iostream>
#include <mutex>

#pragma comment(lib, "ws2_32.lib")

namespace logger {
namespace {

constexpr int kFacilityUser = 1;

std::mutex log_mutex;
std::ofstream log_file;
Level console_min_level = Level::kInfo;
SOCKET syslog_socket = INVALID_SOCKET;
sockaddr_in syslog_address{};
std::string syslog_tag;
HANDLE event_log = nullptr;

std::tm LocalTime() {
  const std::time_t now = std::time(nullptr);
  std::tm local{};
  localtime_s(&local, &now);
  return local;
}

const char* LevelName(Level level) {
  switch (level) {
    case Level::kInfo:
      return "INFO";
    case Level::kWarning:
      return "WARN";
    case Level::kError:
      return "ERROR";
    case Level::kOff:
      break;
  }
  return "?";
}

// Коды severity из стандарта syslog.
int Severity(Level level) {
  switch (level) {
    case Level::kError:
      return 3;
    case Level::kWarning:
      return 4;
    default:
      return 6;
  }
}

void SendToSyslog(Level level, const std::tm& time,
                  const std::string& message) {
  // Названия месяцев задаются вручную: setlocale сделал бы их русскими.
  static const char* const kMonths[] = {"Jan", "Feb", "Mar", "Apr",
                                        "May", "Jun", "Jul", "Aug",
                                        "Sep", "Oct", "Nov", "Dec"};
  char header[64];
  std::snprintf(header, sizeof(header), "<%d>%s %2d %02d:%02d:%02d ",
                kFacilityUser * 8 + Severity(level), kMonths[time.tm_mon],
                time.tm_mday, time.tm_hour, time.tm_min, time.tm_sec);
  char host[256] = "localhost";
  gethostname(host, sizeof(host) - 1);
  const std::string packet =
      header + std::string(host) + " " + syslog_tag + ": " + message;
  // Ошибки отправки игнорируются: лог не должен ронять программу.
  sendto(syslog_socket, packet.data(), static_cast<int>(packet.size()), 0,
         reinterpret_cast<const sockaddr*>(&syslog_address),
         sizeof(syslog_address));
}

// Журнал событий принимает UTF-16, а весь текст в программе - UTF-8.
std::wstring ToWide(const std::string& text) {
  if (text.empty()) return {};
  const int size = static_cast<int>(text.size());
  const int wide_size =
      MultiByteToWideChar(CP_UTF8, 0, text.data(), size, nullptr, 0);
  std::wstring wide(wide_size, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.data(), size, wide.data(), wide_size);
  return wide;
}

void SendToEventLog(Level level, const std::string& message) {
  WORD type = EVENTLOG_INFORMATION_TYPE;
  if (level == Level::kWarning) type = EVENTLOG_WARNING_TYPE;
  if (level == Level::kError) type = EVENTLOG_ERROR_TYPE;
  const std::wstring wide = ToWide(message);
  const wchar_t* text = wide.c_str();
  ReportEventW(event_log, type, 0, 1, nullptr, 1, 0, &text, nullptr);
}

void Write(Level level, const std::string& message) {
  const std::lock_guard<std::mutex> lock(log_mutex);
  const std::tm time = LocalTime();
  char stamp[32];
  std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &time);
  const std::string line =
      std::string(stamp) + " [" + LevelName(level) + "] " + message;

  if (level >= console_min_level) std::cerr << line << '\n';
  if (log_file.is_open()) log_file << line << std::endl;
  if (syslog_socket != INVALID_SOCKET) SendToSyslog(level, time, message);
  if (event_log != nullptr) SendToEventLog(level, message);
}

}  // namespace

void Init(const std::string& file_path, Level console_level) {
  bool opened = false;
  {
    const std::lock_guard<std::mutex> lock(log_mutex);
    console_min_level = console_level;
    log_file.open(file_path, std::ios::app);
    opened = log_file.is_open();
  }
  if (!opened) Warning("Не удалось открыть файл лога: " + file_path);
}

void EnableEventLog(const std::string& source) {
  bool enabled = false;
  {
    const std::lock_guard<std::mutex> lock(log_mutex);
    event_log = RegisterEventSourceA(nullptr, source.c_str());
    enabled = event_log != nullptr;
  }
  if (!enabled) Warning("Не удалось открыть журнал событий Windows");
}

void EnableSyslog(const std::string& tag, const std::string& host,
                  std::uint16_t port) {
  bool enabled = false;
  {
    const std::lock_guard<std::mutex> lock(log_mutex);
    WSADATA wsa;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0 &&
        inet_pton(AF_INET, host.c_str(), &address.sin_addr) == 1) {
      syslog_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
      syslog_address = address;
      syslog_tag = tag;
      enabled = syslog_socket != INVALID_SOCKET;
    }
  }
  if (!enabled) Warning("Не удалось включить syslog: " + host);
}

void Info(const std::string& message) { Write(Level::kInfo, message); }
void Warning(const std::string& message) { Write(Level::kWarning, message); }
void Error(const std::string& message) { Write(Level::kError, message); }

}  // namespace logger
