#pragma once

#include <string>

// Консоль работает в CP1251, JSON-файлы хранятся в UTF-8.
std::string CP1251ToUTF8(const std::string& str);
std::string UTF8ToCP1251(const std::string& str);
