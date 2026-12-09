#include "windows_guard_script_builder.h"

#include <windows.h>

#include <sstream>
#include <string>
#include <vector>

#include "../utils/windows_string_utils.h"

namespace xue_hua_navite_auto_update {

std::wstring WindowsGuardScriptBuilder::ResolveTempDirectory() {
  wchar_t temp_dir_buf[MAX_PATH] = {0};
  DWORD temp_len = GetTempPathW(MAX_PATH, temp_dir_buf);
  if (temp_len == 0) {
    return L"C:\\Windows\\Temp\\";
  }
  if (temp_len >= MAX_PATH) {
    std::vector<wchar_t> dyn_buf(temp_len + 1, L'\0');
    DWORD actual_len =
        GetTempPathW(static_cast<DWORD>(dyn_buf.size()), dyn_buf.data());
    if (actual_len > 0 && actual_len < dyn_buf.size()) {
      return std::wstring(dyn_buf.data(), actual_len);
    }
    return L"C:\\Windows\\Temp\\";
  }
  return std::wstring(temp_dir_buf, temp_len);
}

std::wstring WindowsGuardScriptBuilder::BuildScriptContent(
    uint32_t main_pid,
    const std::wstring& package_path,
    const std::wstring& target_exe,
    const std::wstring& target_dir,
    bool show_progress_dialog,
    const std::vector<std::wstring>& relaunch_args) {
  // Build Inno Setup command-line arguments:
  // - showProgressDialog == true  -> /SILENT /SUPPRESSMSGBOXES /NORESTART /SP- /CLOSEAPPLICATIONS
  // - showProgressDialog == false -> /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP- /CLOSEAPPLICATIONS
  const std::wstring inno_mode =
      show_progress_dialog ? L"/SILENT" : L"/VERYSILENT";

  std::wstringstream relaunch_args_ps;
  relaunch_args_ps << L"@(";
  for (size_t i = 0; i < relaunch_args.size(); ++i) {
    if (i > 0) relaunch_args_ps << L", ";
    relaunch_args_ps << L"'"
                     << WindowsStringUtils::EscapePowerShellSingleQuoted(
                            relaunch_args[i])
                     << L"'";
  }
  relaunch_args_ps << L")";

  std::wstringstream ps_content;
  ps_content
      << L"$ErrorActionPreference = 'SilentlyContinue'\r\n"
      << L"$mainPid = " << main_pid << L"\r\n"
      << L"$installerPath = '"
      << WindowsStringUtils::EscapePowerShellSingleQuoted(package_path)
      << L"'\r\n"
      << L"$targetExe = '"
      << WindowsStringUtils::EscapePowerShellSingleQuoted(target_exe)
      << L"'\r\n"
      << L"$targetDir = '"
      << WindowsStringUtils::EscapePowerShellSingleQuoted(target_dir)
      << L"'\r\n"
      << L"$relaunchArgs = " << relaunch_args_ps.str() << L"\r\n"
      << L"$logPath = Join-Path $env:TEMP 'xue_hua_updater_guard.log'\r\n"
      << L"\"$(Get-Date -Format o) guard_start pid=$PID mainPid=$mainPid\" | "
         L"Out-File -LiteralPath $logPath -Append -Encoding utf8\r\n"
      << L"\r\n"
      << L"# 1. Wait for the main Flutter application process to exit\r\n"
      << L"for ($i = 0; $i -lt 300; $i++) {\r\n"
      << L"  $proc = Get-Process -Id $mainPid -ErrorAction SilentlyContinue\r\n"
      << L"  if ($null -eq $proc) { break }\r\n"
      << L"  Start-Sleep -Milliseconds 100\r\n"
      << L"}\r\n"
      << L"\r\n"
      << L"# 2. Launch Inno Setup installer and block until completion\r\n"
      << L"$innoArgs = @('" << inno_mode
      << L"', '/SUPPRESSMSGBOXES', '/NORESTART', '/SP-', '/CLOSEAPPLICATIONS')\r\n"
      << L"try {\r\n"
      << L"  Start-Process -FilePath $installerPath -ArgumentList $innoArgs -Wait -WorkingDirectory $targetDir\r\n"
      << L"} catch {\r\n"
      << L"  # User may have cancelled UAC or installer failed; fall through to relaunch guard\r\n"
      << L"}\r\n"
      << L"\r\n"
      << L"Start-Sleep -Milliseconds 400\r\n"
      << L"\r\n"
      << L"# 3. Check if Inno Setup [Run] already started the target executable\r\n"
      << L"$alreadyRunning = $false\r\n"
      << L"$procName = [System.IO.Path]::GetFileNameWithoutExtension($targetExe)\r\n"
      << L"$candidates = Get-Process -Name $procName -ErrorAction SilentlyContinue\r\n"
      << L"foreach ($c in $candidates) {\r\n"
      << L"  if ($c.Id -ne $mainPid) {\r\n"
      << L"    $alreadyRunning = $true\r\n"
      << L"    break\r\n"
      << L"  }\r\n"
      << L"}\r\n"
      << L"\r\n"
      << L"# 4. Guarantee 100% relaunch via ShellExecute / Start-Process if not running\r\n"
      << L"if (-not $alreadyRunning -and (Test-Path -LiteralPath $targetExe)) {\r\n"
      << L"  if ($relaunchArgs.Count -gt 0) {\r\n"
      << L"    Start-Process -FilePath $targetExe -ArgumentList $relaunchArgs -WorkingDirectory $targetDir\r\n"
      << L"  } else {\r\n"
      << L"    Start-Process -FilePath $targetExe -WorkingDirectory $targetDir\r\n"
      << L"  }\r\n"
      << L"}\r\n"
      << L"\r\n"
      << L"\"$(Get-Date -Format o) guard_done alreadyRunning=$alreadyRunning\" | "
         L"Out-File -LiteralPath $logPath -Append -Encoding utf8\r\n"
      << L"Remove-Item -LiteralPath $MyInvocation.MyCommand.Path -Force -ErrorAction SilentlyContinue\r\n";

  return ps_content.str();
}

}  // namespace xue_hua_navite_auto_update
