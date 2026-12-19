#pragma once

#include <chrono>
#include <filesystem>
#include <string>
#include <system_error>

// Переходит во временную папку и возвращается обратно при выходе из области.
// Нужна тестам, которые работают с файлами в текущей папке
// (server_db.json, local_repos.json).
class TempCwd {
 public:
  TempCwd() : previous_(std::filesystem::current_path()) {
    static int counter = 0;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch();
    path_ = std::filesystem::temp_directory_path() /
            ("customgit_cwd_" + std::to_string(stamp.count()) + "_" +
             std::to_string(counter++));
    std::filesystem::create_directories(path_);
    std::filesystem::current_path(path_);
  }
  ~TempCwd() {
    std::error_code error;
    std::filesystem::current_path(previous_, error);
    std::filesystem::remove_all(path_, error);
  }
  TempCwd(const TempCwd&) = delete;
  TempCwd& operator=(const TempCwd&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path previous_;
  std::filesystem::path path_;
};
