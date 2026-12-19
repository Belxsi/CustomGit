#pragma once

#include <cstdint>
#include <string>

// Потокобезопасный логгер: консоль (stderr), файл,
// журнал событий Windows и syslog.
namespace logger {

enum class Level { kInfo, kWarning, kError, kOff };

// Открывает файл лога на дозапись. В консоль попадают сообщения не ниже
// console_level (kOff - ничего), в остальные приемники - все.
void Init(const std::string& file_path, Level console_level = Level::kInfo);

// Включает запись в журнал событий Windows (раздел "Приложение").
void EnableEventLog(const std::string& source);

// Включает отправку на syslog-сервер по UDP (формат RFC 3164).
void EnableSyslog(const std::string& tag, const std::string& host = "127.0.0.1",
                  std::uint16_t port = 514);

void Info(const std::string& message);
void Warning(const std::string& message);
void Error(const std::string& message);

}  // namespace logger
