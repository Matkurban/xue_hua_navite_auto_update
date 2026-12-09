#ifndef FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_UPDATER_LAUNCHER_H_
#define FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_UPDATER_LAUNCHER_H_

#include <flutter_linux/flutter_linux.h>

namespace xue_hua_navite_auto_update {

class LinuxUpdaterLauncher {
 public:
  static FlMethodResponse* HandleInstallAndRelaunch(FlValue* args);
};

}  // namespace xue_hua_navite_auto_update

#endif  // FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_UPDATER_LAUNCHER_H_
