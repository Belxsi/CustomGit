// Один раз перед всеми тестами: лог только в файл, консоль в UTF-8, Winsock.
#include <winsock2.h>
#include <windows.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>

#include "../Common/Logger.h"

namespace {

class TestSetup : public Catch::EventListenerBase {
 public:
  using Catch::EventListenerBase::EventListenerBase;

  void testRunStarting(Catch::TestRunInfo const&) override {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    logger::Init("tests.log", logger::Level::kOff);
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
  }

  void testRunEnded(Catch::TestRunStats const&) override { WSACleanup(); }
};

}  // namespace

CATCH_REGISTER_LISTENER(TestSetup)
