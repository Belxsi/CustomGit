#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <utility>

#include "../Common/Types.h"
#include "../Server/ServerHandler.h"
#include "TestUtils.h"

namespace {

DataBlock Request(const std::string& command,
                  std::map<std::string, std::string> params = {}) {
  DataBlock db;
  db.m_params = std::move(params);
  db.m_params["/"] = command;
  return db;
}

Result CreateRepo(const std::string& name) {
  return ServerHandler::ProcessRequest(Request("repos", {{"-name", name}}));
}

Result AddCommit(const std::string& repo, const std::string& commit,
                 const std::string& data) {
  return ServerHandler::ProcessRequest(
      Request("commit", {{"-name", repo},
                         {"-commit_name", commit},
                         {"-data", data}}));
}

// Байты с нулями и значениями выше 0x7F: проверяет base64 в базе.
std::string Binary(std::size_t size) {
  std::string data(size, '\0');
  for (std::size_t i = 0; i < size; ++i) data[i] = static_cast<char>(i * 7);
  return data;
}

}  // namespace

TEST_CASE("ServerHandler: запрос без команды и неизвестная команда",
          "[server]") {
  TempCwd cwd;

  CHECK(ServerHandler::ProcessRequest(DataBlock{}).error);
  CHECK(ServerHandler::ProcessRequest(Request("no_such_command")).error);
}

TEST_CASE("ServerHandler: создание репозитория", "[server]") {
  TempCwd cwd;

  SECTION("новый репозиторий создается, база появляется на диске") {
    const Result res = CreateRepo("first");
    CHECK_FALSE(res.error);
    CHECK(std::filesystem::exists("server_db.json"));
  }

  SECTION("повторное создание с тем же именем - ошибка") {
    REQUIRE_FALSE(CreateRepo("first").error);
    CHECK(CreateRepo("first").error);
  }

  SECTION("без имени - ошибка") {
    CHECK(ServerHandler::ProcessRequest(Request("repos")).error);
  }

  SECTION("русское имя сохраняется и находится в списке") {
    REQUIRE_FALSE(CreateRepo("Мой репозиторий").error);
    const Result list = ServerHandler::ProcessRequest(Request("replist"));
    CHECK_FALSE(list.error);
    CHECK(list.message.find("Мой репозиторий") != std::string::npos);
  }
}

TEST_CASE("ServerHandler: список репозиториев", "[server]") {
  TempCwd cwd;

  SECTION("пустая база дает пустой список без ошибки") {
    const Result res = ServerHandler::ProcessRequest(Request("replist"));
    CHECK_FALSE(res.error);
  }

  SECTION("в списке есть все созданные репозитории") {
    REQUIRE_FALSE(CreateRepo("alpha").error);
    REQUIRE_FALSE(CreateRepo("beta").error);
    const Result res = ServerHandler::ProcessRequest(Request("replist"));
    CHECK(res.message.find("alpha") != std::string::npos);
    CHECK(res.message.find("beta") != std::string::npos);
  }
}

TEST_CASE("ServerHandler: коммит и clone возвращают те же байты",
          "[server]") {
  TempCwd cwd;
  REQUIRE_FALSE(CreateRepo("repo").error);

  // Длины 0..3 проверяют все варианты добивки base64.
  for (std::size_t size : {0u, 1u, 2u, 3u, 4u, 1000u, 100000u}) {
    const std::string data = Binary(size);
    const std::string commit = "c" + std::to_string(size);
    REQUIRE_FALSE(AddCommit("repo", commit, data).error);

    const Result got = ServerHandler::ProcessRequest(
        Request("clone", {{"-name", "repo"}, {"-commit", commit}}));
    INFO("размер данных: " << size);
    CHECK_FALSE(got.error);
    CHECK(got.payload == data);
  }
}

TEST_CASE("ServerHandler: clone без -commit отдает последний коммит",
          "[server]") {
  TempCwd cwd;
  REQUIRE_FALSE(CreateRepo("repo").error);
  REQUIRE_FALSE(AddCommit("repo", "one", "first").error);
  REQUIRE_FALSE(AddCommit("repo", "two", "second").error);

  const Result res =
      ServerHandler::ProcessRequest(Request("clone", {{"-name", "repo"}}));

  CHECK_FALSE(res.error);
  CHECK(res.payload == "second");
}

TEST_CASE("ServerHandler: clone пустого репозитория - ошибка", "[server]") {
  TempCwd cwd;
  REQUIRE_FALSE(CreateRepo("repo").error);

  CHECK(ServerHandler::ProcessRequest(Request("clone", {{"-name", "repo"}}))
            .error);
}

TEST_CASE("ServerHandler: rollback", "[server]") {
  TempCwd cwd;
  REQUIRE_FALSE(CreateRepo("repo").error);
  REQUIRE_FALSE(AddCommit("repo", "one", "first").error);
  REQUIRE_FALSE(AddCommit("repo", "two", "second").error);

  SECTION("возвращает указанный, а не последний коммит") {
    const Result res = ServerHandler::ProcessRequest(
        Request("rollback", {{"-name", "repo"}, {"-commit", "one"}}));
    CHECK_FALSE(res.error);
    CHECK(res.payload == "first");
  }

  SECTION("без -commit - ошибка") {
    CHECK(ServerHandler::ProcessRequest(
              Request("rollback", {{"-name", "repo"}}))
              .error);
  }

  SECTION("несуществующий коммит - ошибка") {
    CHECK(ServerHandler::ProcessRequest(
              Request("rollback", {{"-name", "repo"}, {"-commit", "zzz"}}))
              .error);
  }
}

TEST_CASE("ServerHandler: ошибки при коммите", "[server]") {
  TempCwd cwd;

  SECTION("репозиторий не существует") {
    CHECK(AddCommit("ghost", "c", "data").error);
  }

  SECTION("коммит с таким именем уже есть") {
    REQUIRE_FALSE(CreateRepo("repo").error);
    REQUIRE_FALSE(AddCommit("repo", "c", "data").error);
    CHECK(AddCommit("repo", "c", "other").error);
  }

  SECTION("не хватает параметров") {
    REQUIRE_FALSE(CreateRepo("repo").error);
    CHECK(ServerHandler::ProcessRequest(
              Request("commit", {{"-name", "repo"}, {"-commit_name", "c"}}))
              .error);
  }
}

TEST_CASE("ServerHandler: список коммитов идет по порядку создания",
          "[server]") {
  TempCwd cwd;
  REQUIRE_FALSE(CreateRepo("repo").error);
  REQUIRE_FALSE(AddCommit("repo", "Первый", "a").error);
  REQUIRE_FALSE(AddCommit("repo", "Второй", "b").error);

  const Result res =
      ServerHandler::ProcessRequest(Request("comlist", {{"-name", "repo"}}));

  CHECK_FALSE(res.error);
  const auto first = res.message.find("Первый");
  const auto second = res.message.find("Второй");
  REQUIRE(first != std::string::npos);
  REQUIRE(second != std::string::npos);
  CHECK(first < second);

  CHECK(ServerHandler::ProcessRequest(Request("comlist", {{"-name", "nope"}}))
            .error);
}

TEST_CASE("ServerHandler: данные переживают перезапуск (читаются с диска)",
          "[server]") {
  TempCwd cwd;
  REQUIRE_FALSE(CreateRepo("repo").error);
  REQUIRE_FALSE(AddCommit("repo", "c", Binary(500)).error);

  // Каждый запрос заново читает базу, поэтому это и есть "после перезапуска".
  const Result res = ServerHandler::ProcessRequest(
      Request("rollback", {{"-name", "repo"}, {"-commit", "c"}}));
  CHECK(res.payload == Binary(500));
}

TEST_CASE("ServerHandler: wipe_all удаляет базу", "[server]") {
  TempCwd cwd;
  REQUIRE_FALSE(CreateRepo("repo").error);
  REQUIRE(std::filesystem::exists("server_db.json"));

  const Result res = ServerHandler::ProcessRequest(Request("wipe_all"));

  CHECK_FALSE(res.error);
  CHECK_FALSE(std::filesystem::exists("server_db.json"));
  // Повторная очистка без базы не должна падать.
  CHECK_FALSE(ServerHandler::ProcessRequest(Request("wipe_all")).error);
}

TEST_CASE("ServerHandler: поврежденная база не затирается", "[server]") {
  TempCwd cwd;
  const std::string broken = "{ это не json";
  {
    std::ofstream f("server_db.json", std::ios::binary);
    f << broken;
  }

  CHECK(CreateRepo("repo").error);
  CHECK(ServerHandler::ProcessRequest(Request("replist")).error);

  {
      std::ifstream f("server_db.json", std::ios::binary);
      const std::string after((std::istreambuf_iterator<char>(f)),
          std::istreambuf_iterator<char>());
      CHECK(after == broken);
  }

  // А wipe_all должен уметь починить такую ситуацию.
  CHECK_FALSE(ServerHandler::ProcessRequest(Request("wipe_all")).error);
  CHECK_FALSE(CreateRepo("repo").error);
}
