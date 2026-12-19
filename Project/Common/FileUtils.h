#pragma once

#include <string>

// Упаковка папки в байтовую строку и обратно.
// Формат записи: u32 длина пути, путь, u64 размер файла, содержимое.
class FileUtils {
 public:
  // Бросает std::runtime_error, если файл не читается.
  static std::string PackDirectory(const std::string& folder_path);

  // Возвращает число файлов. Бросает std::runtime_error на поврежденных данных,
  // при этом до проверки всего пакета на диск ничего не пишется.
  static int UnpackDirectory(const std::string& payload,
                             const std::string& dest_path);
};
