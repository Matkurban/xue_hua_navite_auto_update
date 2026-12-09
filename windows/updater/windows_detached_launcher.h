#ifndef FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_DETACHED_LAUNCHER_H_
#define FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_DETACHED_LAUNCHER_H_

#include <string>

namespace xue_hua_navite_auto_update {

class WindowsDetachedLauncher {
 public:
  static std::wstring ResolvePowerShellExecutable();
  static bool LaunchDetachedUpdaterGuard(const std::wstring& script_path);
};

}  // namespace xue_hua_navite_auto_update

#endif  // FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_DETACHED_LAUNCHER_H_
