#include <catch2/catch_test_macros.hpp>
#include <stdexcept>
#include <string>

#include "../Common/Protocol.h"

namespace {

// Бинарные данные с нулями и байтами выше 0x7F, как в реальных пакетах файлов.
std::string BinaryData(std::size_t size) {
  std::string data(size, '\0');
  for (std::size_t i = 0; i < size; ++i) {
    data[i] = static_cast<char>(i % 256);
  }
  return data;
}

}  // namespace

TEST_CASE("Protocol: DataBlock туда и обратно", "[protocol]") {
  DataBlock original;
  original.m_params["/"] = "commit";
  original.m_params["-name"] = "Привет";
  original.m_params["-data"] = BinaryData(100000);
  original.error = true;

  const DataBlock restored =
      Protocol::deserializeDataBlock(Protocol::serialize(original));

  CHECK(restored.m_params == original.m_params);
  CHECK(restored.error == original.error);
}

TEST_CASE("Protocol: пустой DataBlock", "[protocol]") {
  const DataBlock restored =
      Protocol::deserializeDataBlock(Protocol::serialize(DataBlock{}));
  CHECK(restored.m_params.empty());
  CHECK_FALSE(restored.error);
}

TEST_CASE("Protocol: Result туда и обратно", "[protocol]") {
  Result original;
  original.message = "Получен коммит";
  original.error = true;
  original.quit = true;
  original.payload = BinaryData(100000);

  const Result restored =
      Protocol::deserializeResult(Protocol::serialize(original));

  CHECK(restored.message == original.message);
  CHECK(restored.error == original.error);
  CHECK(restored.quit == original.quit);
  CHECK(restored.payload == original.payload);
}

TEST_CASE("Protocol: Result с пустыми полями", "[protocol]") {
  const Result restored =
      Protocol::deserializeResult(Protocol::serialize(Result{}));
  CHECK(restored.message.empty());
  CHECK_FALSE(restored.error);
  CHECK_FALSE(restored.quit);
  CHECK(restored.payload.empty());
}

TEST_CASE("Protocol: мусор вместо данных вызывает исключение", "[protocol]") {
  // Незавершенное число переменной длины - заведомо битое сообщение.
  const std::string garbage("\xFF\xFF\xFF\xFF\xFF", 5);
  CHECK_THROWS_AS(Protocol::deserializeDataBlock(garbage),
                  std::runtime_error);
  CHECK_THROWS_AS(Protocol::deserializeResult(garbage), std::runtime_error);
}
