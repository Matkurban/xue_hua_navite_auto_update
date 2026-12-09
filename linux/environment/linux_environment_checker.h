#ifndef FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_ENVIRONMENT_CHECKER_H_
#define FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_ENVIRONMENT_CHECKER_H_

#include <flutter_linux/flutter_linux.h>

#include <string>

namespace xue_hua_navite_auto_update {

class LinuxEnvironmentChecker {
 public:
  static std::string GetCurrentExecutablePath();
  static bool IsRunningInSandbox();
  static FlMethodResponse* CheckEnvironment();
};

}  // namespace xue_hua_navite_auto_update

#endif  // FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_ENVIRONMENT_CHECKER_H_
