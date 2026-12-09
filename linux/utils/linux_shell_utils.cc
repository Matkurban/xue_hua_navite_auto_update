#include "linux_shell_utils.h"

namespace xue_hua_navite_auto_update {

std::string LinuxShellUtils::ShellSingleQuoteEscape(const std::string& input) {
  std::string out = "'";
  for (char c : input) {
    if (c == '\'') {
      out += "'\\''";
    } else {
      out.push_back(c);
    }
  }
  out.push_back('\'');
  return out;
}

std::string LinuxShellUtils::LookupStringField(FlValue* map,
                                               const char* key,
                                               const char* fallback) {
  if (map == nullptr || fl_value_get_type(map) != FL_VALUE_TYPE_MAP) {
    return fallback;
  }
  FlValue* val = fl_value_lookup_string(map, key);
  if (val != nullptr && fl_value_get_type(val) == FL_VALUE_TYPE_STRING) {
    return fl_value_get_string(val);
  }
  return fallback;
}

}  // namespace xue_hua_navite_auto_update
