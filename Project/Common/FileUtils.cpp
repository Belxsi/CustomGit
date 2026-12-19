#include "FileUtils.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "Logger.h"

namespace fs = std::filesystem;

namespace {

struct Entry {
  fs::path path;
  std::string_view data;
};

template <typename T>
void AppendNumber(T value, std::string* out) {
  out->append(reinterpret_cast<const char*>(&value), sizeof(value));
}

std::string_view ReadBytes(std::string_view payload, std::uint64_t size,
                           std::size_t* offset) {
  if (size > payload.size() - *offset) {
    throw std::runtime_error("Поврежденный пакет файлов");
  }
  const std::string_view result =
      payload.substr(*offset, static_cast<std::size_t>(size));
  *offset += static_cast<std::size_t>(size);
  return result;
}

template <typename T>
T ReadNumber(std::string_view payload, std::size_t* offset) {
  T value{};
  std::memcpy(&value, ReadBytes(payload, sizeof(T), offset).data(), sizeof(T));
  return value;
}

// Запрещает пути, ведущие за пределы папки назначения.
bool IsSafeRelativePath(const fs::path& path) {
  if (path.empty() || path.has_root_path()) return false;
  for (const fs::path& part : path) {
    if (part == "..") return false;
  }
  return true;
}

std::vector<Entry> ParsePayload(std::string_view payload) {
  std::vector<Entry> entries;
  std::size_t offset = 0;
  while (offset < payload.size()) {
    const auto path_size = ReadNumber<std::uint32_t>(payload, &offset);
    const fs::path path(std::string(ReadBytes(payload, path_size, &offset)));
    if (!IsSafeRelativePath(path)) {
      throw std::runtime_error("Недопустимый путь в пакете файлов");
    }
    const auto file_size = ReadNumber<std::uint64_t>(payload, &offset);
    entries.push_back({path, ReadBytes(payload, file_size, &offset)});
  }
  return entries;
}

}  // namespace

std::string FileUtils::PackDirectory(const std::string& folder_path) {
  std::string payload;
  int file_count = 0;
  for (const auto& entry : fs::recursive_directory_iterator(folder_path)) {
    if (!entry.is_regular_file()) continue;

    const std::string relative_path =
        fs::relative(entry.path(), folder_path).string();
    std::ifstream file(entry.path(), std::ios::binary);
    if (!file) {
      throw std::runtime_error("Не удалось прочитать файл: " + relative_path);
    }
    const std::string content{std::istreambuf_iterator<char>(file),
                              std::istreambuf_iterator<char>()};

    AppendNumber(static_cast<std::uint32_t>(relative_path.size()), &payload);
    payload += relative_path;
    AppendNumber(static_cast<std::uint64_t>(content.size()), &payload);
    payload += content;
    ++file_count;
  }
  logger::Info("Упаковано файлов: " + std::to_string(file_count) +
               ", байт: " + std::to_string(payload.size()));
  return payload;
}

int FileUtils::UnpackDirectory(const std::string& payload,
                               const std::string& dest_path) {
  const std::vector<Entry> entries = ParsePayload(payload);
  fs::create_directories(dest_path);

  for (const Entry& entry : entries) {
    const fs::path full_path = fs::path(dest_path) / entry.path;
    fs::create_directories(full_path.parent_path());

    std::ofstream file(full_path, std::ios::binary);
    file.write(entry.data.data(),
               static_cast<std::streamsize>(entry.data.size()));
    file.close();
    if (!file) {
      throw std::runtime_error("Не удалось записать файл: " +
                               entry.path.string());
    }
  }
  logger::Info("Распаковано файлов: " + std::to_string(entries.size()) + " в " +
               dest_path);
  return static_cast<int>(entries.size());
}
