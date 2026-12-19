#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <string>

#include "../Client/ConfigManager.h"
#include "TestUtils.h"

TEST_CASE("ConfigManager: без файла список пустой", "[config]") {
  TempCwd cwd;

  CHECK(ConfigManager::LoadRepos().empty());
}

TEST_CASE("ConfigManager: сохранение и чтение", "[config]") {
  TempCwd cwd;

  ConfigManager::SaveRepo("a", "remote_a", "C:\\work\\a");
  ConfigManager::SaveRepo("b", "remote_b", "C:\\work\\b");

  const auto repos = ConfigManager::LoadRepos();
  REQUIRE(repos.size() == 2);
  CHECK(repos[0].alias == "a");
  CHECK(repos[0].remoteName == "remote_a");
  CHECK(repos[0].path == "C:\\work\\a");
  CHECK(repos[1].alias == "b");
}

TEST_CASE("ConfigManager: тот же алиас обновляет запись, а не дублирует",
          "[config]") {
  TempCwd cwd;

  ConfigManager::SaveRepo("a", "old_remote", "old_path");
  ConfigManager::SaveRepo("a", "new_remote", "new_path");

  const auto repos = ConfigManager::LoadRepos();
  REQUIRE(repos.size() == 1);
  CHECK(repos[0].remoteName == "new_remote");
  CHECK(repos[0].path == "new_path");
}

TEST_CASE("ConfigManager: русский текст не искажается", "[config]") {
  TempCwd cwd;

  ConfigManager::SaveRepo("Мой клон", "Репозиторий", "D:\\Проекты\\Курсовая");

  const auto repos = ConfigManager::LoadRepos();
  REQUIRE(repos.size() == 1);
  CHECK(repos[0].alias == "Мой клон");
  CHECK(repos[0].remoteName == "Репозиторий");
  CHECK(repos[0].path == "D:\\Проекты\\Курсовая");
}

TEST_CASE("ConfigManager: ClearAll очищает список", "[config]") {
  TempCwd cwd;
  ConfigManager::SaveRepo("a", "r", "p");
  REQUIRE_FALSE(ConfigManager::LoadRepos().empty());

  ConfigManager::ClearAll();

  CHECK(ConfigManager::LoadRepos().empty());
  // После очистки можно снова сохранять.
  ConfigManager::SaveRepo("b", "r", "p");
  CHECK(ConfigManager::LoadRepos().size() == 1);
}

TEST_CASE("ConfigManager: поврежденный файл не роняет программу", "[config]") {
  TempCwd cwd;
  {
    std::ofstream f("local_repos.json");
    f << "{ не json";
  }

  CHECK(ConfigManager::LoadRepos().empty());

  // Сохранение поверх мусора начинает файл заново.
  ConfigManager::SaveRepo("a", "r", "p");
  CHECK(ConfigManager::LoadRepos().size() == 1);
}

TEST_CASE("ConfigManager: запись без нужных полей пропускает весь файл",
          "[config]") {
  TempCwd cwd;
  {
    std::ofstream f("local_repos.json");
    f << R"({"clones":[{"alias":"a"}]})";
  }

  CHECK_NOTHROW(ConfigManager::LoadRepos());
}
