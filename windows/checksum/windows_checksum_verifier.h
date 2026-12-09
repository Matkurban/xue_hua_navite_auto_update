#ifndef FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_CHECKSUM_VERIFIER_H_
#define FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_CHECKSUM_VERIFIER_H_

#include <string>

namespace xue_hua_navite_auto_update {

class WindowsChecksumVerifier {
 public:
  static bool VerifyFileSha256(const std::wstring& file_path,
                               const std::string& expected_hex);
};

}  // namespace xue_hua_navite_auto_update

#endif  // FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_CHECKSUM_VERIFIER_H_
