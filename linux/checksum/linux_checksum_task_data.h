#ifndef FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_CHECKSUM_TASK_DATA_H_
#define FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_CHECKSUM_TASK_DATA_H_

#include <flutter_linux/flutter_linux.h>

#include <string>

namespace xue_hua_navite_auto_update {

struct LinuxChecksumTaskData {
  std::string file_path;
  std::string expected_sha256;
  FlMethodCall* method_call = nullptr;
};

}  // namespace xue_hua_navite_auto_update

#endif  // FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_CHECKSUM_TASK_DATA_H_
