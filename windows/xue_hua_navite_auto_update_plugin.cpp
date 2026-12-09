#include "xue_hua_navite_auto_update_plugin.h"
#include "xue_hua_navite_auto_update_plugin_private.h"

#include <windows.h>

#include <flutter/method_channel.h>
#include <flutter/plugin_registrar_windows.h>
#include <flutter/standard_method_codec.h>

#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "checksum/windows_checksum_verifier.h"
#include "environment/windows_environment_checker.h"
#include "updater/windows_detached_launcher.h"
#include "updater/windows_guard_script_builder.h"
#include "utils/windows_string_utils.h"

namespace xue_hua_navite_auto_update {

std::wstring EscapePowerShellSingleQuoted(const std::wstring& input) {
  return WindowsStringUtils::EscapePowerShellSingleQuoted(input);
}

std::wstring ResolvePowerShellExecutable() {
  return WindowsDetachedLauncher::ResolvePowerShellExecutable();
}

bool LaunchDetachedUpdaterGuard(const std::wstring& script_path) {
  return WindowsDetachedLauncher::LaunchDetachedUpdaterGuard(script_path);
}

// static
void XueHuaNaviteAutoUpdatePlugin::RegisterWithRegistrar(
    flutter::PluginRegistrarWindows *registrar) {
  auto channel =
      std::make_unique<flutter::MethodChannel<flutter::EncodableValue>>(
          registrar->messenger(), "xue_hua_navite_auto_update",
          &flutter::StandardMethodCodec::GetInstance());

  auto plugin = std::make_unique<XueHuaNaviteAutoUpdatePlugin>();

  channel->SetMethodCallHandler(
      [plugin_pointer = plugin.get()](const auto &call, auto result) {
        plugin_pointer->HandleMethodCall(call, std::move(result));
      });

  registrar->AddPlugin(std::move(plugin));
}

XueHuaNaviteAutoUpdatePlugin::XueHuaNaviteAutoUpdatePlugin() {}

XueHuaNaviteAutoUpdatePlugin::~XueHuaNaviteAutoUpdatePlugin() {}

void XueHuaNaviteAutoUpdatePlugin::HandleMethodCall(
    const flutter::MethodCall<flutter::EncodableValue> &method_call,
    std::unique_ptr<flutter::MethodResult<flutter::EncodableValue>> result) {
  const std::string& method = method_call.method_name();

  if (method == "checkEnvironment") {
    result->Success(flutter::EncodableValue(CheckEnvironment()));
    return;
  }

  if (method == "verifyPackageChecksum") {
    const auto* args = std::get_if<flutter::EncodableMap>(method_call.arguments());
    if (!args) {
      result->Error("INVALID_ARGUMENTS", "Expected argument map.");
      return;
    }
    auto file_it = args->find(flutter::EncodableValue("filePath"));
    auto sha_it = args->find(flutter::EncodableValue("expectedSha256"));
    if (file_it == args->end() || sha_it == args->end() ||
        !std::holds_alternative<std::string>(file_it->second) ||
        !std::holds_alternative<std::string>(sha_it->second)) {
      result->Error("INVALID_ARGUMENTS",
                    "filePath and expectedSha256 are required.");
      return;
    }
    const std::wstring file_path_wide =
        WindowsStringUtils::Utf8ToWide(std::get<std::string>(file_it->second));
    const std::string expected_sha = std::get<std::string>(sha_it->second);
    std::thread([file_path_wide, expected_sha,
                 res = std::move(result)]() mutable {
      const bool matched = VerifyFileSha256(file_path_wide, expected_sha);
      res->Success(flutter::EncodableValue(matched));
    }).detach();
    return;
  }

  if (method == "installAndRelaunch") {
    const auto* args = std::get_if<flutter::EncodableMap>(method_call.arguments());
    if (!args) {
      result->Error("INVALID_ARGUMENTS", "Expected argument map.");
      return;
    }
    HandleInstallAndRelaunch(*args, std::move(result));
    return;
  }

  result->NotImplemented();
}

flutter::EncodableMap XueHuaNaviteAutoUpdatePlugin::CheckEnvironment() const {
  return WindowsEnvironmentChecker::CheckEnvironment();
}

bool XueHuaNaviteAutoUpdatePlugin::VerifyFileSha256(
    const std::wstring& file_path, const std::string& expected_hex) {
  return WindowsChecksumVerifier::VerifyFileSha256(file_path, expected_hex);
}

void XueHuaNaviteAutoUpdatePlugin::HandleInstallAndRelaunch(
    const flutter::EncodableMap& args,
    std::unique_ptr<flutter::MethodResult<flutter::EncodableValue>> result) {
  auto pkg_it = args.find(flutter::EncodableValue("packagePath"));
  if (pkg_it == args.end() ||
      !std::holds_alternative<std::string>(pkg_it->second)) {
    result->Error("INVALID_ARGUMENTS", "packagePath is required.");
    return;
  }

  const std::string package_path_utf8 = std::get<std::string>(pkg_it->second);
  const std::wstring package_path =
      WindowsStringUtils::Utf8ToWide(package_path_utf8);
  DWORD attrs = GetFileAttributesW(package_path.c_str());
  if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
    result->Error("PACKAGE_NOT_FOUND",
                  "Installer .exe does not exist at the specified packagePath.");
    return;
  }

  // Validate packageType (when non-empty, only "exe" is allowed; when empty,
  // packagePath must end with ".exe").
  std::string raw_type;
  auto type_it = args.find(flutter::EncodableValue("packageType"));
  if (type_it != args.end() &&
      std::holds_alternative<std::string>(type_it->second)) {
    raw_type = WindowsStringUtils::ToLowerAscii(
        WindowsStringUtils::TrimAscii(std::get<std::string>(type_it->second)));
  }
  if (!raw_type.empty()) {
    if (raw_type != "exe") {
      result->Error(
          "UNSUPPORTED_PACKAGE_TYPE",
          "Windows only supports .exe packages. Got packageType: " + raw_type);
      return;
    }
  } else if (!WindowsStringUtils::EndsWithIgnoreCase(package_path_utf8,
                                                     ".exe")) {
    result->Error("UNSUPPORTED_PACKAGE_TYPE",
                  "Windows only supports .exe packages.");
    return;
  }

  // Block self-update inside MSIX / Microsoft Store sandbox containers.
  if (WindowsEnvironmentChecker::IsRunningInMsixContainer()) {
    result->Error(
        "ENVIRONMENT_BLOCKED",
        "Application is running inside a Windows MSIX / Microsoft Store "
        "container. Use standard Win32 / Inno Setup distribution for "
        "self-updating.",
        flutter::EncodableValue("runningInSandboxOrStore"));
    return;
  }

  bool show_progress_dialog = true;
  auto show_it = args.find(flutter::EncodableValue("showProgressDialog"));
  if (show_it != args.end() &&
      std::holds_alternative<bool>(show_it->second)) {
    show_progress_dialog = std::get<bool>(show_it->second);
  }

  bool exit_current_app = true;
  auto exit_it = args.find(flutter::EncodableValue("exitCurrentApp"));
  if (exit_it != args.end() &&
      std::holds_alternative<bool>(exit_it->second)) {
    exit_current_app = std::get<bool>(exit_it->second);
  }

  std::vector<std::wstring> relaunch_args;
  auto args_it = args.find(flutter::EncodableValue("relaunchArgs"));
  if (args_it != args.end() &&
      std::holds_alternative<flutter::EncodableList>(args_it->second)) {
    const auto& list = std::get<flutter::EncodableList>(args_it->second);
    for (const auto& item : list) {
      if (std::holds_alternative<std::string>(item)) {
        relaunch_args.push_back(
            WindowsStringUtils::Utf8ToWide(std::get<std::string>(item)));
      }
    }
  }

  const std::wstring target_exe =
      WindowsEnvironmentChecker::GetCurrentExecutablePath();
  const std::wstring target_dir =
      WindowsEnvironmentChecker::GetParentDirectory(target_exe);
  const DWORD current_pid = GetCurrentProcessId();

  const std::wstring temp_dir =
      WindowsGuardScriptBuilder::ResolveTempDirectory();
  const std::wstring script_path =
      temp_dir + L"xue_hua_updater_guard_" + std::to_wstring(current_pid) +
      L"_" + std::to_wstring(GetTickCount()) + L".ps1";

  const std::wstring ps_content = WindowsGuardScriptBuilder::BuildScriptContent(
      static_cast<uint32_t>(current_pid), package_path, target_exe, target_dir,
      show_progress_dialog, relaunch_args);

  // Write UTF-8 with BOM so Windows PowerShell 5.1 reads Unicode paths and CJK text accurately.
  const std::string utf8_script = WindowsStringUtils::WideToUtf8(ps_content);
  if (!WindowsStringUtils::WriteUtf8BomFile(script_path, utf8_script)) {
    result->Error("UPDATER_SCRIPT_WRITE_FAILED",
                  "Failed to write detached updater guard script in %TEMP%.");
    return;
  }

  if (!LaunchDetachedUpdaterGuard(script_path)) {
    DeleteFileW(script_path.c_str());
    result->Error("UPDATER_LAUNCH_FAILED",
                  "Failed to launch a detached updater guard that can survive "
                  "the current process exiting.");
    return;
  }

  result->Success();

  if (exit_current_app) {
    const DWORD main_thread_id = GetCurrentThreadId();
    std::thread([main_thread_id]() {
      Sleep(150);
      PostThreadMessageW(main_thread_id, WM_QUIT, 0, 0);
      Sleep(600);
      ExitProcess(0);
    }).detach();
  }
}

}  // namespace xue_hua_navite_auto_update
