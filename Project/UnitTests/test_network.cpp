#include <catch2/catch_test_macros.hpp>

#include "../Common/Network.h"

#include <ws2tcpip.h>

#include <cstdint>
#include <string>
#include <thread>

namespace {

// Пара соединенных сокетов на 127.0.0.1: client пишет, server читает.
class LoopbackPair {
 public:
  LoopbackPair() {
    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    REQUIRE(listener != INVALID_SOCKET);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    addr.sin_port = 0;  // Система сама выберет свободный порт.
    REQUIRE(bind(listener, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) ==
            0);
    REQUIRE(listen(listener, 1) == 0);
    int length = sizeof(addr);
    REQUIRE(getsockname(listener, reinterpret_cast<sockaddr*>(&addr),
                        &length) == 0);

    client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    REQUIRE(client != INVALID_SOCKET);
    REQUIRE(connect(client, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) ==
            0);
    server = accept(listener, nullptr, nullptr);
    closesocket(listener);
    REQUIRE(server != INVALID_SOCKET);
  }
  ~LoopbackPair() {
    CloseClient();
    if (server != INVALID_SOCKET) closesocket(server);
  }
  LoopbackPair(const LoopbackPair&) = delete;
  LoopbackPair& operator=(const LoopbackPair&) = delete;

  void CloseClient() {
    if (client != INVALID_SOCKET) closesocket(client);
    client = INVALID_SOCKET;
  }

  SOCKET client = INVALID_SOCKET;
  SOCKET server = INVALID_SOCKET;
};

void SendRaw(SOCKET sock, const std::string& bytes) {
  REQUIRE(send(sock, bytes.data(), static_cast<int>(bytes.size()), 0) ==
          static_cast<int>(bytes.size()));
}

}  // namespace

TEST_CASE("Network: кадр доходит без изменений", "[network]") {
  LoopbackPair pair;
  REQUIRE(network::SendFrame(pair.client, "hello"));

  std::string received;
  REQUIRE(network::RecvFrame(pair.server, &received));
  CHECK(received == "hello");
}

TEST_CASE("Network: пустой кадр", "[network]") {
  LoopbackPair pair;
  REQUIRE(network::SendFrame(pair.client, ""));

  std::string received = "старое значение";
  REQUIRE(network::RecvFrame(pair.server, &received));
  CHECK(received.empty());
}

TEST_CASE("Network: длина передается 4 байтами big-endian", "[network]") {
  LoopbackPair pair;
  REQUIRE(network::SendFrame(pair.client, "abc"));

  char raw[7] = {};
  REQUIRE(recv(pair.server, raw, sizeof(raw), MSG_WAITALL) == 7);
  CHECK(std::string(raw, 7) == std::string("\x00\x00\x00\x03" "abc", 7));
}

TEST_CASE("Network: несколько кадров подряд сохраняют порядок", "[network]") {
  LoopbackPair pair;
  REQUIRE(network::SendFrame(pair.client, "first"));
  REQUIRE(network::SendFrame(pair.client, "second"));
  REQUIRE(network::SendFrame(pair.client, "third"));

  std::string received;
  REQUIRE(network::RecvFrame(pair.server, &received));
  CHECK(received == "first");
  REQUIRE(network::RecvFrame(pair.server, &received));
  CHECK(received == "second");
  REQUIRE(network::RecvFrame(pair.server, &received));
  CHECK(received == "third");
}

TEST_CASE("Network: большой кадр с бинарными данными", "[network]") {
  LoopbackPair pair;
  std::string big(1024 * 1024, '\0');
  for (std::size_t i = 0; i < big.size(); ++i) {
    big[i] = static_cast<char>(i % 251);
  }

  // Мегабайт не помещается в буфер сокета, поэтому отправляем из потока.
  bool sent = false;
  std::thread sender([&] { sent = network::SendFrame(pair.client, big); });
  std::string received;
  const bool ok = network::RecvFrame(pair.server, &received);
  sender.join();

  CHECK(sent);
  REQUIRE(ok);
  CHECK(received == big);
}

TEST_CASE("Network: закрытое соединение дает false", "[network]") {
  LoopbackPair pair;
  pair.CloseClient();

  std::string received;
  CHECK_FALSE(network::RecvFrame(pair.server, &received));
}

TEST_CASE("Network: кадр больше лимита отвергается", "[network]") {
  LoopbackPair pair;
  const std::uint32_t too_big = htonl(network::kMaxFrameSize + 1);
  SendRaw(pair.client, std::string(reinterpret_cast<const char*>(&too_big),
                                   sizeof(too_big)));

  std::string received;
  CHECK_FALSE(network::RecvFrame(pair.server, &received));
}

TEST_CASE("Network: обрыв посреди кадра дает false", "[network]") {
  LoopbackPair pair;
  // Обещаем 10 байт, присылаем 3 и закрываем соединение.
  SendRaw(pair.client, std::string("\x00\x00\x00\x0A" "abc", 7));
  pair.CloseClient();

  std::string received;
  CHECK_FALSE(network::RecvFrame(pair.server, &received));
}
