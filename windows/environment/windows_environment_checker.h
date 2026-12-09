#ifndef FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_ENVIRONMENT_CHECKER_H_
#define FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_ENVIRONMENT_CHECKER_H_

#include <flutter/encodable_value.h>

#include <string>

namespace xue_hua_navite_auto_update {

class WindowsEnvironmentChecker {
 public:
  static flutter::EncodableMap CheckEnvironment();
  static std::wstring GetCurrentExecutablePath();
  static std::wstring GetParentDirectory(const std::wstring& path);
  static bool IsRunningInMsixContainer();
  static bool CanWriteToDirectory(const std::wstring& directory_path);
};

}  // namespace xue_hua_navite_auto_update

#endif  // FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_ENVIRONMENT_CHECKER_H_
