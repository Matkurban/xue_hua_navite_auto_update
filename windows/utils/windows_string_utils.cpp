#include "windows_string_utils.h"

#include <windows.h>

#include <algorithm>
#include <cctype>

namespace xue_hua_navite_auto_update {

std::wstring WindowsStringUtils::Utf8ToWide(const std::string& utf8) {
  if (utf8.empty()) return std::wstring();
  int count = MultiByteToWideChar(CP_UTF8, 0, utf8.data(),
                                  static_cast<int>(utf8.size()), nullptr, 0);
  if (count <= 0) return std::wstring();
  std::wstring wide(count, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()),
                      wide.data(), count);
  return wide;
}

std::string WindowsStringUtils::WideToUtf8(const std::wstring& wide) {
  if (wide.empty()) return std::string();
  int count = WideCharToMultiByte(CP_UTF8, 0, wide.data(),
                                  static_cast<int>(wide.size()), nullptr, 0,
                                  nullptr, nullptr);
  if (count <= 0) return std::string();
  std::string utf8(count, '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                      utf8.data(), count, nullptr, nullptr);
  return utf8;
}

std::string WindowsStringUtils::ToLowerAscii(std::string input) {
  std::transform(
      input.begin(), input.end(), input.begin(),
      [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return input;
}

std::string WindowsStringUtils::TrimAscii(const std::string& input) {
  size_t start = 0;
  while (start < input.size() &&
         std::isspace(static_cast<unsigned char>(input[start]))) {
    ++start;
  }
  size_t end = input.size();
  while (end > start &&
         std::isspace(static_cast<unsigned char>(input[end - 1]))) {
    --end;
  }
  return input.substr(start, end - start);
}

bool WindowsStringUtils::EndsWithIgnoreCase(const std::string& value,
                                            const std::string& suffix) {
  if (value.size() < suffix.size()) {
    return false;
  }
  const std::string lower_value = ToLowerAscii(value);
  const std::string lower_suffix = ToLowerAscii(suffix);
  return lower_value.compare(lower_value.size() - lower_suffix.size(),
                             lower_suffix.size(), lower_suffix) == 0;
}

std::wstring WindowsStringUtils::EscapePowerShellSingleQuoted(
    const std::wstring& input) {
  std::wstring out;
  out.reserve(input.size() + 8);
  for (wchar_t ch : input) {
    if (ch == L'\'') {
      out += L"''";
    } else {
      out.push_back(ch);
    }
  }
  return out;
}

bool WindowsStringUtils::WriteUtf8BomFile(const std::wstring& path,
                                          const std::string& utf8) {
  HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                            nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                            nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    return false;
  }
  const unsigned char bom[3] = {0xEF, 0xBB, 0xBF};
  DWORD written = 0;
  BOOL ok = WriteFile(file, bom, 3, &written, nullptr);
  if (ok) {
    ok = WriteFile(file, utf8.data(), static_cast<DWORD>(utf8.size()),
                   &written, nullptr);
  }
  FlushFileBuffers(file);
  CloseHandle(file);
  return ok == TRUE;
}

}  // namespace xue_hua_navite_auto_update
