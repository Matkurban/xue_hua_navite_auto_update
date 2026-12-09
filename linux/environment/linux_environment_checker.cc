#include "linux_environment_checker.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <limits.h>
#include <unistd.h>

#include <cstring>
#include <string>

namespace xue_hua_navite_auto_update {

std::string LinuxEnvironmentChecker::GetCurrentExecutablePath() {
  char buf[PATH_MAX] = {0};
  ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (len <= 0) {
    return "";
  }
  buf[len] = '\0';
  return std::string(buf);
}

bool LinuxEnvironmentChecker::IsRunningInSandbox() {
  const gchar* snap_env = g_getenv("SNAP");
  const gchar* flatpak_env = g_getenv("FLATPAK_ID");
  return (snap_env != nullptr && strlen(snap_env) > 0) ||
         (flatpak_env != nullptr && strlen(flatpak_env) > 0) ||
         g_file_test("/.flatpak-info", G_FILE_TEST_EXISTS);
}

FlMethodResponse* LinuxEnvironmentChecker::CheckEnvironment() {
  std::string exe_path = GetCurrentExecutablePath();
  const gchar* appimage_env = g_getenv("APPIMAGE");
  gint64 pid = static_cast<gint64>(getpid());

  std::string bundle_path;
  if (appimage_env != nullptr && strlen(appimage_env) > 0) {
    bundle_path = appimage_env;
  } else {
    g_autofree gchar* dir = g_path_get_dirname(exe_path.c_str());
    bundle_path = (dir != nullptr) ? dir : "";
  }

  // 1. Detect Snap or Flatpak sandbox containers
  if (IsRunningInSandbox()) {
    g_autoptr(FlValue) map = fl_value_new_map();
    fl_value_set_string_take(map, "platform", fl_value_new_string("linux"));
    fl_value_set_string_take(map, "executablePath",
                             fl_value_new_string(exe_path.c_str()));
    fl_value_set_string_take(map, "bundlePath",
                             fl_value_new_string(bundle_path.c_str()));
    fl_value_set_string_take(map, "processId", fl_value_new_int(pid));
    fl_value_set_string_take(map, "canAutoUpdate", fl_value_new_bool(FALSE));
    fl_value_set_string_take(map, "requiresElevation",
                             fl_value_new_bool(FALSE));
    fl_value_set_string_take(map, "blockReason",
                             fl_value_new_string("runningInSandboxOrStore"));
    fl_value_set_string_take(
        map, "statusMessage",
        fl_value_new_string(
            "Application is running inside a Snap or Flatpak container. Use .AppImage, .deb, or .rpm distribution for in-place auto-update."));
    return FL_METHOD_RESPONSE(fl_method_success_response_new(map));
  }

  // 2. Determine whether privilege elevation (Polkit pkexec) is required.
  //    - When running from an $APPIMAGE in a user-writable folder, no elevation is needed.
  //    - When installed via .deb / .rpm into /usr or /opt, Polkit pkexec elevation is required.
  bool requires_elevation = true;
  std::string status_message =
      "Ready for system package (.deb / .rpm) auto-update via Polkit (pkexec).";

  if (appimage_env != nullptr && strlen(appimage_env) > 0) {
    g_autofree gchar* appimage_dir = g_path_get_dirname(appimage_env);
    bool dir_writable =
        (appimage_dir != nullptr && g_access(appimage_dir, W_OK) == 0);
    bool file_writable = (g_access(appimage_env, W_OK) == 0);
    requires_elevation = !(dir_writable && file_writable);
    status_message =
        requires_elevation
            ? "Running as AppImage in a protected directory; privilege elevation will be required."
            : "Running as AppImage in a user-writable directory; passwordless in-place replacement is ready.";
  }

  g_autoptr(FlValue) map = fl_value_new_map();
  fl_value_set_string_take(map, "platform", fl_value_new_string("linux"));
  fl_value_set_string_take(map, "executablePath",
                           fl_value_new_string(exe_path.c_str()));
  fl_value_set_string_take(map, "bundlePath",
                           fl_value_new_string(bundle_path.c_str()));
  fl_value_set_string_take(map, "processId", fl_value_new_int(pid));
  fl_value_set_string_take(map, "canAutoUpdate", fl_value_new_bool(TRUE));
  fl_value_set_string_take(map, "requiresElevation",
                           fl_value_new_bool(requires_elevation));
  fl_value_set_string_take(map, "blockReason", fl_value_new_string("none"));
  fl_value_set_string_take(map, "statusMessage",
                           fl_value_new_string(status_message.c_str()));
  return FL_METHOD_RESPONSE(fl_method_success_response_new(map));
}

}  // namespace xue_hua_navite_auto_update
