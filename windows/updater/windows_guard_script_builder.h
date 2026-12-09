#ifndef FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_GUARD_SCRIPT_BUILDER_H_
#define FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_GUARD_SCRIPT_BUILDER_H_

#include <cstdint>
#include <string>
#include <vector>

namespace xue_hua_navite_auto_update {

class WindowsGuardScriptBuilder {
 public:
  static std::wstring ResolveTempDirectory();

  static std::wstring BuildScriptContent(
      uint32_t main_pid,
      const std::wstring& package_path,
      const std::wstring& target_exe,
      const std::wstring& target_dir,
      bool show_progress_dialog,
      const std::vector<std::wstring>& relaunch_args);
};

}  // namespace xue_hua_navite_auto_update

#endif  // FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_GUARD_SCRIPT_BUILDER_H_
