#ifndef FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_STRING_UTILS_H_
#define FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_STRING_UTILS_H_

#include <string>

namespace xue_hua_navite_auto_update {

class WindowsStringUtils {
 public:
  static std::wstring Utf8ToWide(const std::string& utf8);
  static std::string WideToUtf8(const std::wstring& wide);
  static std::string ToLowerAscii(std::string input);
  static std::string TrimAscii(const std::string& input);
  static bool EndsWithIgnoreCase(const std::string& value,
                                 const std::string& suffix);
  static std::wstring EscapePowerShellSingleQuoted(const std::wstring& input);
  static bool WriteUtf8BomFile(const std::wstring& path,
                               const std::string& utf8);
};

}  // namespace xue_hua_navite_auto_update

#endif  // FLUTTER_PLUGIN_XUE_HUA_NAVITE_AUTO_UPDATE_WINDOWS_STRING_UTILS_H_
