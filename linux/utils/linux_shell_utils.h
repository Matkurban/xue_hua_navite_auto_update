#ifndef FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_SHELL_UTILS_H_
#define FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_SHELL_UTILS_H_

#include <flutter_linux/flutter_linux.h>

#include <string>

namespace xue_hua_navite_auto_update {

class LinuxShellUtils {
 public:
  static std::string ShellSingleQuoteEscape(const std::string& input);
  static std::string LookupStringField(FlValue* map,
                                       const char* key,
                                       const char* fallback);
};

}  // namespace xue_hua_navite_auto_update

#endif  // FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_SHELL_UTILS_H_
