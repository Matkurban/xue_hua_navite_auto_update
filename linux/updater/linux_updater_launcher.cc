#include "linux_updater_launcher.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>

#include <cstring>
#include <string>

#include "../environment/linux_environment_checker.h"
#include "../utils/linux_shell_utils.h"

namespace xue_hua_navite_auto_update {

FlMethodResponse* LinuxUpdaterLauncher::HandleInstallAndRelaunch(
    FlValue* args) {
  if (args == nullptr || fl_value_get_type(args) != FL_VALUE_TYPE_MAP) {
    return FL_METHOD_RESPONSE(fl_method_error_response_new(
        "INVALID_ARGUMENTS", "Expected argument map.", nullptr));
  }

  // Block self-update inside Snap or Flatpak sandbox containers.
  if (LinuxEnvironmentChecker::IsRunningInSandbox()) {
    return FL_METHOD_RESPONSE(fl_method_error_response_new(
        "ENVIRONMENT_BLOCKED",
        "Application is running inside a Snap or Flatpak container. Use .AppImage, .deb, or .rpm distribution for in-place auto-update.",
        nullptr));
  }

  std::string package_path =
      LinuxShellUtils::LookupStringField(args, "packagePath", "");
  std::string package_type =
      LinuxShellUtils::LookupStringField(args, "packageType", "");
  if (package_path.empty() ||
      !g_file_test(package_path.c_str(), G_FILE_TEST_IS_REGULAR)) {
    return FL_METHOD_RESPONSE(fl_method_error_response_new(
        "PACKAGE_NOT_FOUND",
        "Update package file does not exist at packagePath.", nullptr));
  }

  // Canonicalize package_path to an absolute path so apt-get treats .deb as a
  // local file rather than a repository package name.
  g_autofree gchar* canonical_pkg_path =
      g_canonicalize_filename(package_path.c_str(), nullptr);
  if (canonical_pkg_path != nullptr && strlen(canonical_pkg_path) > 0) {
    package_path = canonical_pkg_path;
  }

  // Normalize packageType if needed
  g_autofree gchar* lower_type = g_ascii_strdown(package_type.c_str(), -1);
  std::string normalized_type = lower_type != nullptr ? lower_type : "";
  if (normalized_type.empty()) {
    g_autofree gchar* lower_path = g_ascii_strdown(package_path.c_str(), -1);
    if (g_str_has_suffix(lower_path, ".appimage")) {
      normalized_type = "appimage";
    } else if (g_str_has_suffix(lower_path, ".deb")) {
      normalized_type = "deb";
    } else if (g_str_has_suffix(lower_path, ".rpm")) {
      normalized_type = "rpm";
    }
  }

  if (normalized_type != "appimage" && normalized_type != "deb" &&
      normalized_type != "rpm") {
    return FL_METHOD_RESPONSE(fl_method_error_response_new(
        "UNSUPPORTED_PACKAGE_TYPE",
        "Linux only supports .AppImage, .deb, and .rpm packages.", nullptr));
  }

  const gchar* appimage_env = g_getenv("APPIMAGE");
  if (normalized_type == "appimage" &&
      (appimage_env == nullptr || strlen(appimage_env) == 0)) {
    return FL_METHOD_RESPONSE(fl_method_error_response_new(
        "MISSING_APPIMAGE_ENV",
        "Cannot perform AppImage in-place update because the $APPIMAGE environment variable is not set.",
        nullptr));
  }

  bool show_progress_dialog = true;
  FlValue* show_val = fl_value_lookup_string(args, "showProgressDialog");
  if (show_val != nullptr &&
      fl_value_get_type(show_val) == FL_VALUE_TYPE_BOOL) {
    show_progress_dialog = fl_value_get_bool(show_val);
  }

  bool exit_current_app = true;
  FlValue* exit_val = fl_value_lookup_string(args, "exitCurrentApp");
  if (exit_val != nullptr &&
      fl_value_get_type(exit_val) == FL_VALUE_TYPE_BOOL) {
    exit_current_app = fl_value_get_bool(exit_val);
  }

  FlValue* strings_map = fl_value_lookup_string(args, "strings");
  std::string window_title =
      LinuxShellUtils::LookupStringField(strings_map, "windowTitle", "正在更新应用");
  std::string waiting_text = LinuxShellUtils::LookupStringField(
      strings_map, "waitingForAppExitText", "正在等待主程序安全关闭...");
  std::string installing_text = LinuxShellUtils::LookupStringField(
      strings_map, "installingUpdateText", "正在安装新版本应用...");
  std::string relaunching_text = LinuxShellUtils::LookupStringField(
      strings_map, "relaunchingText", "更新完成，正在重新启动应用...");
  std::string rollback_text = LinuxShellUtils::LookupStringField(
      strings_map, "rollingBackText", "更新已取消或遇到异常，正在恢复旧版本...");

  // Build forwarded relaunch command-line arguments
  std::string relaunch_args_escaped;
  FlValue* relaunch_list = fl_value_lookup_string(args, "relaunchArgs");
  if (relaunch_list != nullptr &&
      fl_value_get_type(relaunch_list) == FL_VALUE_TYPE_LIST) {
    size_t count = fl_value_get_length(relaunch_list);
    for (size_t i = 0; i < count; ++i) {
      FlValue* item = fl_value_get_list_value(relaunch_list, i);
      if (item != nullptr && fl_value_get_type(item) == FL_VALUE_TYPE_STRING) {
        relaunch_args_escaped += " ";
        relaunch_args_escaped +=
            LinuxShellUtils::ShellSingleQuoteEscape(fl_value_get_string(item));
      }
    }
  }

  std::string exe_path = LinuxEnvironmentChecker::GetCurrentExecutablePath();
  std::string target_launch_binary =
      (normalized_type == "appimage" && appimage_env != nullptr)
          ? std::string(appimage_env)
          : exe_path;

  pid_t main_pid = getpid();
  g_autofree gchar* script_path = g_strdup_printf(
      "%s/xue_hua_linux_updater_%d_%ld.sh", g_get_tmp_dir(),
      static_cast<int>(main_pid), static_cast<long>(g_get_real_time()));

  std::string script = "#!/usr/bin/env bash\n";
  script += "set +e\n";
  script += "MAIN_PID=" + std::to_string(main_pid) + "\n";
  script += "PKG_PATH=" + LinuxShellUtils::ShellSingleQuoteEscape(package_path) + "\n";
  script += "PKG_TYPE=" + LinuxShellUtils::ShellSingleQuoteEscape(normalized_type) + "\n";
  script += "TARGET_BIN=" + LinuxShellUtils::ShellSingleQuoteEscape(target_launch_binary) + "\n";
  script += "SHOW_PROGRESS=" + std::string(show_progress_dialog ? "1" : "0") + "\n";
  script += "TITLE_TEXT=" + LinuxShellUtils::ShellSingleQuoteEscape(window_title) + "\n";
  script += "WAITING_TEXT=" + LinuxShellUtils::ShellSingleQuoteEscape(waiting_text) + "\n";
  script += "INSTALLING_TEXT=" + LinuxShellUtils::ShellSingleQuoteEscape(installing_text) + "\n";
  script += "RELAUNCH_TEXT=" + LinuxShellUtils::ShellSingleQuoteEscape(relaunching_text) + "\n";
  script += "ROLLBACK_TEXT=" + LinuxShellUtils::ShellSingleQuoteEscape(rollback_text) + "\n";
  script += R"SH(
FIFO_PATH="/tmp/xue_hua_zenity_fifo_${MAIN_PID}_$$"
FIFO_CREATED=0
ZENITY_PID=""

start_progress_ui() {
  if [ "$SHOW_PROGRESS" = "1" ] && command -v zenity >/dev/null 2>&1; then
    if mkfifo "$FIFO_PATH" 2>/dev/null; then
      FIFO_CREATED=1
      exec 3<>"$FIFO_PATH"
      zenity --progress \
        --title="$TITLE_TEXT" \
        --text="$WAITING_TEXT" \
        --percentage=15 \
        --auto-close \
        --no-cancel \
        --width=420 < "$FIFO_PATH" >/dev/null 2>&1 &
      ZENITY_PID=$!
    fi
  fi
}

update_progress_ui() {
  local pct="$1"
  local msg="$2"
  if [ -n "$ZENITY_PID" ] && kill -0 "$ZENITY_PID" 2>/dev/null; then
    echo "$pct" >&3 2>/dev/null || true
    echo "# $msg" >&3 2>/dev/null || true
  fi
}

close_progress_ui() {
  if [ -n "$ZENITY_PID" ] && kill -0 "$ZENITY_PID" 2>/dev/null; then
    echo "100" >&3 2>/dev/null || true
    kill "$ZENITY_PID" >/dev/null 2>&1 || true
  fi
  if [ "$FIFO_CREATED" = "1" ]; then
    exec 3>&- 2>/dev/null || true
    rm -f "$FIFO_PATH"
  fi
}

start_progress_ui
update_progress_ui 15 "$WAITING_TEXT"

# 1. Wait for main Flutter application process to exit
ELAPSED=0
while kill -0 "$MAIN_PID" 2>/dev/null && [ $ELAPSED -lt 300 ]; do
  sleep 0.1
  ELAPSED=$((ELAPSED + 1))
done

INSTALL_OK=0

# 2. Execute format-specific installation
if [ "$PKG_TYPE" = "appimage" ]; then
  update_progress_ui 50 "$INSTALLING_TEXT"
  chmod +x "$PKG_PATH"
  BAK_PATH="${TARGET_BIN}.bak"
  if [ -w "$TARGET_BIN" ] && [ -w "$(dirname "$TARGET_BIN")" ]; then
    cp -f "$TARGET_BIN" "$BAK_PATH" 2>/dev/null || true
    if mv -f "$PKG_PATH" "$TARGET_BIN" && chmod +x "$TARGET_BIN"; then
      rm -f "$BAK_PATH"
      INSTALL_OK=1
    else
      update_progress_ui 85 "$ROLLBACK_TEXT"
      if [ -f "$BAK_PATH" ]; then
        mv -f "$BAK_PATH" "$TARGET_BIN"
        chmod +x "$TARGET_BIN"
      fi
    fi
  else
    if pkexec sh -c '
      src="$1"
      dst="$2"
      bak="$3"
      cp -f "$dst" "$bak" 2>/dev/null || true
      if mv -f "$src" "$dst" && chmod +x "$dst"; then
        rm -f "$bak"
        exit 0
      else
        if [ -f "$bak" ]; then
          mv -f "$bak" "$dst"
          chmod +x "$dst"
        fi
        exit 1
      fi
    ' -- "$PKG_PATH" "$TARGET_BIN" "$BAK_PATH"; then
      INSTALL_OK=1
    else
      update_progress_ui 85 "$ROLLBACK_TEXT"
    fi
  fi
elif [ "$PKG_TYPE" = "deb" ]; then
  update_progress_ui 55 "$INSTALLING_TEXT"
  if command -v apt-get >/dev/null 2>&1; then
    pkexec apt-get install -y --allow-downgrades "$PKG_PATH" && INSTALL_OK=1
  else
    pkexec dpkg -i "$PKG_PATH" && INSTALL_OK=1
  fi
elif [ "$PKG_TYPE" = "rpm" ]; then
  update_progress_ui 55 "$INSTALLING_TEXT"
  if command -v dnf >/dev/null 2>&1; then
    pkexec dnf install -y "$PKG_PATH" && INSTALL_OK=1
  elif command -v zypper >/dev/null 2>&1; then
    pkexec zypper --non-interactive install --allow-unsigned-rpm "$PKG_PATH" && INSTALL_OK=1
  else
    pkexec rpm -Uvh --replacepkgs "$PKG_PATH" && INSTALL_OK=1
  fi
fi

if [ "$INSTALL_OK" = "1" ]; then
  update_progress_ui 100 "$RELAUNCH_TEXT"
else
  update_progress_ui 95 "$ROLLBACK_TEXT"
fi

sleep 0.3
close_progress_ui

# 3. Relaunch application as the current non-root desktop user
)SH";

  script += "nohup \"$TARGET_BIN\"" + relaunch_args_escaped +
            " >/dev/null 2>&1 &\n";
  script += "rm -f -- \"$0\"\n";

  GError* file_err = nullptr;
  if (!g_file_set_contents(script_path, script.c_str(),
                           static_cast<gssize>(script.size()), &file_err)) {
    std::string msg = file_err != nullptr ? file_err->message
                                          : "Failed to write updater script.";
    if (file_err != nullptr) g_error_free(file_err);
    return FL_METHOD_RESPONSE(fl_method_error_response_new(
        "UPDATER_SCRIPT_WRITE_FAILED", msg.c_str(), nullptr));
  }
  g_chmod(script_path, 0700);

  gchar* argv[] = {const_cast<gchar*>("/bin/bash"), script_path, nullptr};
  GError* spawn_err = nullptr;
  gboolean spawned = g_spawn_async(
      nullptr, argv, nullptr,
      static_cast<GSpawnFlags>(G_SPAWN_SEARCH_PATH |
                               G_SPAWN_STDOUT_TO_DEV_NULL |
                               G_SPAWN_STDERR_TO_DEV_NULL),
      nullptr, nullptr, nullptr, &spawn_err);

  if (!spawned) {
    g_unlink(script_path);
    std::string msg = spawn_err != nullptr
                          ? spawn_err->message
                          : "Failed to spawn detached Linux updater process.";
    if (spawn_err != nullptr) g_error_free(spawn_err);
    return FL_METHOD_RESPONSE(fl_method_error_response_new(
        "UPDATER_LAUNCH_FAILED", msg.c_str(), nullptr));
  }

  if (exit_current_app) {
    g_timeout_add(
        150,
        +[](gpointer) -> gboolean {
          exit(0);
          return G_SOURCE_REMOVE;
        },
        nullptr);
  }

  return FL_METHOD_RESPONSE(fl_method_success_response_new(nullptr));
}

}  // namespace xue_hua_navite_auto_update
