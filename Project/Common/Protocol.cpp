#include "Protocol.h"

#include <stdexcept>
#include <string>

#include "Logger.h"
#include "protocol.pb.h"

std::string Protocol::serialize(const DataBlock& db) {
  demo::DataBlock pb;
  for (const auto& [key, value] : db.m_params) {
    (*pb.mutable_params())[key] = value;
  }
  pb.set_error(db.error);

  std::string out;
  if (!pb.SerializeToString(&out)) {
    logger::Error("Не удалось сериализовать DataBlock");
    throw std::runtime_error("Ошибка сериализации DataBlock");
  }
  return out;
}

DataBlock Protocol::deserializeDataBlock(const std::string& data) {
  demo::DataBlock pb;
  if (!pb.ParseFromString(data)) {
    logger::Error("Не удалось разобрать DataBlock, байт: " +
                  std::to_string(data.size()));
    throw std::runtime_error("Ошибка разбора DataBlock");
  }

  DataBlock db;
  for (const auto& [key, value] : pb.params()) {
    db.m_params[key] = value;
  }
  db.error = pb.error();
  return db;
}

std::string Protocol::serialize(const Result& result) {
  demo::Result pb;
  pb.set_message(result.message);
  pb.set_error(result.error);
  pb.set_quit(result.quit);
  pb.set_payload(result.payload);

  std::string out;
  if (!pb.SerializeToString(&out)) {
    logger::Error("Не удалось сериализовать Result");
    throw std::runtime_error("Ошибка сериализации Result");
  }
  return out;
}

Result Protocol::deserializeResult(const std::string& data) {
  demo::Result pb;
  if (!pb.ParseFromString(data)) {
    logger::Error("Не удалось разобрать Result, байт: " +
                  std::to_string(data.size()));
    throw std::runtime_error("Ошибка разбора Result");
  }

  Result result;
  result.message = pb.message();
  result.error = pb.error();
  result.quit = pb.quit();
  result.payload = pb.payload();
  return result;
}
