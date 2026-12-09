#ifndef FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_CHECKSUM_VERIFIER_H_
#define FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_CHECKSUM_VERIFIER_H_

#include <glib.h>

namespace xue_hua_navite_auto_update {

class LinuxChecksumVerifier {
 public:
  static gboolean VerifyFileSha256(const gchar* file_path,
                                   const gchar* expected_sha256);
};

}  // namespace xue_hua_navite_auto_update

#endif  // FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_LINUX_CHECKSUM_VERIFIER_H_
