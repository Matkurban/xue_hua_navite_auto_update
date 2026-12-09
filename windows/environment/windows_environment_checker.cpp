#include "windows_environment_checker.h"

#include <windows.h>
#include <appmodel.h>

#include <cstdint>
#include <string>
#include <vector>

#include "../utils/windows_string_utils.h"

namespace xue_hua_navite_auto_update {

std::wstring WindowsEnvironmentChecker::GetCurrentExecutablePath() {
  std::vector<wchar_t> buffer(MAX_PATH);
  while (true) {
    DWORD copied = GetModuleFileNameW(nullptr, buffer.data(),
                                      static_cast<DWORD>(buffer.size()));
    if (copied == 0) return L"";
    if (copied < buffer.size() - 1) {
      return std::wstring(buffer.data(), copied);
    }
    buffer.resize(buffer.size() * 2);
  }
}

std::wstring WindowsEnvironmentChecker::GetParentDirectory(
    const std::wstring& path) {
  size_t pos = path.find_last_of(L"\\/");
  if (pos == std::wstring::npos) return L"";
  return path.substr(0, pos);
}

bool WindowsEnvironmentChecker::IsRunningInMsixContainer() {
  HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
  if (!kernel32) return false;
  using GetCurrentPackageFullNameFn = LONG(WINAPI*)(UINT32*, PWSTR);
  auto fn = reinterpret_cast<GetCurrentPackageFullNameFn>(
      GetProcAddress(kernel32, "GetCurrentPackageFullName"));
  if (!fn) return false;
  UINT32 length = 0;
  LONG rc = fn(&length, nullptr);
  return rc != APPMODEL_ERROR_NO_PACKAGE;
}

bool WindowsEnvironmentChecker::CanWriteToDirectory(
    const std::wstring& directory_path) {
  if (directory_path.empty()) return false;
  DWORD pid = GetCurrentProcessId();
  DWORD tick = GetTickCount();
  std::wstring probe_path = directory_path + L"\\.xue_hua_write_probe_" +
                            std::to_wstring(pid) + L"_" +
                            std::to_wstring(tick) + L".tmp";
  HANDLE hFile = CreateFileW(
      probe_path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
      FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
  if (hFile == INVALID_HANDLE_VALUE) {
    return false;
  }
  CloseHandle(hFile);
  return true;
}

flutter::EncodableMap WindowsEnvironmentChecker::CheckEnvironment() {
  std::wstring exe_path = GetCurrentExecutablePath();
  std::wstring install_dir = GetParentDirectory(exe_path);
  int64_t pid = static_cast<int64_t>(GetCurrentProcessId());

  if (IsRunningInMsixContainer()) {
    return flutter::EncodableMap{
        {flutter::EncodableValue("platform"),
         flutter::EncodableValue("windows")},
        {flutter::EncodableValue("executablePath"),
         flutter::EncodableValue(WindowsStringUtils::WideToUtf8(exe_path))},
        {flutter::EncodableValue("bundlePath"),
         flutter::EncodableValue(WindowsStringUtils::WideToUtf8(install_dir))},
        {flutter::EncodableValue("processId"), flutter::EncodableValue(pid)},
        {flutter::EncodableValue("canAutoUpdate"),
         flutter::EncodableValue(false)},
        {flutter::EncodableValue("requiresElevation"),
         flutter::EncodableValue(false)},
        {flutter::EncodableValue("blockReason"),
         flutter::EncodableValue("runningInSandboxOrStore")},
        {flutter::EncodableValue("statusMessage"),
         flutter::EncodableValue(
             "Application is running inside a Windows MSIX / Microsoft Store container. Use standard Win32 / Inno Setup distribution for self-updating.")},
    };
  }

  bool writable = CanWriteToDirectory(install_dir);
  bool requires_elevation = !writable;
  std::string status_msg =
      requires_elevation
          ? "Ready for Inno Setup auto-update. Windows UAC elevation will be requested if the installer targets Program Files."
          : "Ready for UAC-free Inno Setup auto-update in user-writable directory.";

  return flutter::EncodableMap{
      {flutter::EncodableValue("platform"), flutter::EncodableValue("windows")},
      {flutter::EncodableValue("executablePath"),
       flutter::EncodableValue(WindowsStringUtils::WideToUtf8(exe_path))},
      {flutter::EncodableValue("bundlePath"),
       flutter::EncodableValue(WindowsStringUtils::WideToUtf8(install_dir))},
      {flutter::EncodableValue("processId"), flutter::EncodableValue(pid)},
      {flutter::EncodableValue("canAutoUpdate"), flutter::EncodableValue(true)},
      {flutter::EncodableValue("requiresElevation"),
       flutter::EncodableValue(requires_elevation)},
      {flutter::EncodableValue("blockReason"),
       flutter::EncodableValue("none")},
      {flutter::EncodableValue("statusMessage"),
       flutter::EncodableValue(status_msg)},
  };
}

}  // namespace xue_hua_navite_auto_update
