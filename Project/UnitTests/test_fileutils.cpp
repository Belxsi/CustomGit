#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <system_error>

#include "../Common/FileUtils.h"

namespace fs = std::filesystem;

namespace {

// Временная папка, которая удаляется вместе с объектом.
class TempDir {
 public:
  TempDir() {
    static int counter = 0;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch();
    path_ = fs::temp_directory_path() /
            ("customgit_test_" + std::to_string(stamp.count()) + "_" +
             std::to_string(counter++));
    fs::create_directories(path_);
  }
  ~TempDir() {
    std::error_code error;
    fs::remove_all(path_, error);
  }
  TempDir(const TempDir&) = delete;
  TempDir& operator=(const TempDir&) = delete;

  const fs::path& path() const { return path_; }

 private:
  fs::path path_;
};

void WriteFile(const fs::path& path, const std::string& content) {
  fs::create_directories(path.parent_path());
  std::ofstream file(path, std::ios::binary);
  file.write(content.data(), static_cast<std::streamsize>(content.size()));
}

std::string ReadFile(const fs::path& path) {
  std::ifstream file(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(file),
          std::istreambuf_iterator<char>()};
}

// Одна запись пакета в формате FileUtils:
// u32 длина пути, путь, u64 размер файла, содержимое.
std::string MakeEntry(const std::string& path, const std::string& data) {
  std::string out;
  const std::uint32_t path_size = static_cast<std::uint32_t>(path.size());
  out.append(reinterpret_cast<const char*>(&path_size), sizeof(path_size));
  out += path;
  const std::uint64_t data_size = data.size();
  out.append(reinterpret_cast<const char*>(&data_size), sizeof(data_size));
  out += data;
  return out;
}

}  // namespace

TEST_CASE("FileUtils: упаковка и распаковка папки", "[fileutils]") {
  TempDir source;
  TempDir target;
  const std::string binary("\x00\x01\xFF\xFE\x00", 5);
  WriteFile(source.path() / "a.txt", "hello");
  WriteFile(source.path() / "sub" / "deep" / "b.bin", binary);
  WriteFile(source.path() / "empty.txt", "");

  const std::string payload = FileUtils::PackDirectory(source.path().string());
  const fs::path out = target.path() / "out";
  const int count = FileUtils::UnpackDirectory(payload, out.string());

  CHECK(count == 3);
  CHECK(ReadFile(out / "a.txt") == "hello");
  CHECK(ReadFile(out / "sub" / "deep" / "b.bin") == binary);
  CHECK(fs::exists(out / "empty.txt"));
  CHECK(ReadFile(out / "empty.txt").empty());
}

TEST_CASE("FileUtils: пустая папка дает пустой пакет", "[fileutils]") {
  TempDir source;
  TempDir target;
  const std::string payload = FileUtils::PackDirectory(source.path().string());
  CHECK(payload.empty());
  CHECK(FileUtils::UnpackDirectory(payload, target.path().string()) == 0);
}

TEST_CASE("FileUtils: несуществующая папка вызывает исключение",
          "[fileutils]") {
  TempDir temp;
  const fs::path missing = temp.path() / "нет_такой";
  CHECK_THROWS(FileUtils::PackDirectory(missing.string()));
}

TEST_CASE("FileUtils: обрезанный пакет отвергается и ничего не пишет",
          "[fileutils]") {
  TempDir target;
  const std::string payload = MakeEntry("x.txt", "data");
  // Любой обрыв внутри единственной записи делает пакет поврежденным.
  for (std::size_t cut = 1; cut < payload.size(); ++cut) {
    const fs::path out = target.path() / ("out" + std::to_string(cut));
    INFO("обрезано до " << cut << " байт");
    CHECK_THROWS_AS(FileUtils::UnpackDirectory(payload.substr(0, cut),
                                               out.string()),
                    std::runtime_error);
    CHECK_FALSE(fs::exists(out));
  }
}

TEST_CASE("FileUtils: пути за пределами папки назначения запрещены",
          "[fileutils]") {
  TempDir target;
  const fs::path out = target.path() / "out";

  const char* const bad_paths[] = {"..\\evil.txt", "../evil.txt",
                                   "sub\\..\\..\\evil.txt", "C:\\evil.txt",
                                   "\\evil.txt", ""};
  for (const char* bad : bad_paths) {
    INFO("путь: " << bad);
    CHECK_THROWS_AS(
        FileUtils::UnpackDirectory(MakeEntry(bad, "x"), out.string()),
        std::runtime_error);
    CHECK_FALSE(fs::exists(target.path() / "evil.txt"));
  }
}

TEST_CASE("FileUtils: плохая запись в конце пакета отменяет всю распаковку",
          "[fileutils]") {
  TempDir target;
  const fs::path out = target.path() / "out";
  const std::string payload =
      MakeEntry("ok.txt", "1") + MakeEntry("..\\bad.txt", "2");

  CHECK_THROWS_AS(FileUtils::UnpackDirectory(payload, out.string()),
                  std::runtime_error);
  CHECK_FALSE(fs::exists(out / "ok.txt"));
}

TEST_CASE("FileUtils: русские имена папок и файлов не искажаются",
          "[fileutils]") {
  TempDir source;
  TempDir target;
  WriteFile(source.path() / "Документы" / "Отчёт.txt", "текст");

  const std::string payload = FileUtils::PackDirectory(source.path().string());
  const fs::path out = target.path() / "out";
  REQUIRE(FileUtils::UnpackDirectory(payload, out.string()) == 1);

  CHECK(ReadFile(out / "Документы" / "Отчёт.txt") == "текст");
}
