#include "Encoding.h"

#include <windows.h>

namespace {

std::string Convert(const std::string& str, UINT from, UINT to) {
  if (str.empty()) return str;
  const int size = static_cast<int>(str.size());
  const int wide_size =
      MultiByteToWideChar(from, 0, str.data(), size, nullptr, 0);
  std::wstring wide(wide_size, L'\0');
  MultiByteToWideChar(from, 0, str.data(), size, wide.data(), wide_size);

  const int out_size = WideCharToMultiByte(to, 0, wide.data(), wide_size,
                                           nullptr, 0, nullptr, nullptr);
  std::string out(out_size, '\0');
  WideCharToMultiByte(to, 0, wide.data(), wide_size, out.data(), out_size,
                      nullptr, nullptr);
  return out;
}

}  // namespace

std::string CP1251ToUTF8(const std::string& str) {
  return Convert(str, 1251, CP_UTF8);
}

std::string UTF8ToCP1251(const std::string& str) {
  return Convert(str, CP_UTF8, 1251);
}
