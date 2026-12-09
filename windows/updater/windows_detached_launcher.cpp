#include "windows_detached_launcher.h"

#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <shellapi.h>

// UNICODE windows.h maps GetObject -> GetObjectW (wingdi). That macro must be
// undefined *before* wbemidl.h so IWbemServices::GetObject is declared as
// GetObject (not GetObjectW). Do not restore it: the later call uses the
// same name. GDI GetObject is unused in this TU.
#ifdef GetObject
#pragma push_macro("GetObject")
#undef GetObject
#endif
#include <wbemidl.h>

#include <string>
#include <vector>

namespace xue_hua_navite_auto_update {

namespace {

bool WaitForProcessToStayAlive(HANDLE process, DWORD timeout_ms) {
  if (!process || process == INVALID_HANDLE_VALUE) {
    return false;
  }
  return WaitForSingleObject(process, timeout_ms) == WAIT_TIMEOUT;
}

bool LaunchViaCreateProcess(const std::wstring& exe_path,
                            const std::wstring& command_line,
                            DWORD extra_flags,
                            HANDLE* out_process) {
  std::vector<wchar_t> mutable_cmd(command_line.begin(), command_line.end());
  mutable_cmd.push_back(L'\0');

  STARTUPINFOW si;
  ZeroMemory(&si, sizeof(si));
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESHOWWINDOW;
  si.wShowWindow = SW_HIDE;

  PROCESS_INFORMATION pi;
  ZeroMemory(&pi, sizeof(pi));

  // CREATE_NO_WINDOW hides the console. Do not combine it with
  // DETACHED_PROCESS: MSDN documents that CREATE_NO_WINDOW is then ignored,
  // and powershell.exe's ConsoleHost often exits before -File runs.
  const DWORD flags = CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP |
                      CREATE_UNICODE_ENVIRONMENT | extra_flags;

  BOOL created = CreateProcessW(
      exe_path.empty() ? nullptr : exe_path.c_str(), mutable_cmd.data(),
      nullptr, nullptr, FALSE, flags, nullptr, nullptr, &si, &pi);
  if (!created) {
    return false;
  }
  CloseHandle(pi.hThread);
  if (out_process) {
    *out_process = pi.hProcess;
  } else {
    CloseHandle(pi.hProcess);
  }
  return true;
}

bool LaunchViaShellExecute(const std::wstring& exe_path,
                           const std::wstring& parameters,
                           HANDLE* out_process) {
  SHELLEXECUTEINFOW sei;
  ZeroMemory(&sei, sizeof(sei));
  sei.cbSize = sizeof(sei);
  sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC;
  sei.lpVerb = L"open";
  sei.lpFile = exe_path.c_str();
  sei.lpParameters = parameters.c_str();
  sei.nShow = SW_HIDE;
  if (!ShellExecuteExW(&sei)) {
    return false;
  }
  if (out_process) {
    *out_process = sei.hProcess;
  } else if (sei.hProcess) {
    CloseHandle(sei.hProcess);
  }
  return true;
}

bool LaunchViaWmi(const std::wstring& command_line, DWORD* out_pid) {
  HRESULT hr_init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  const bool uninit = SUCCEEDED(hr_init);

  IWbemLocator* locator = nullptr;
  HRESULT hr = CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IWbemLocator,
                                reinterpret_cast<void**>(&locator));
  if (FAILED(hr) || locator == nullptr) {
    if (uninit) CoUninitialize();
    return false;
  }

  IWbemServices* services = nullptr;
  BSTR resource = SysAllocString(L"ROOT\\CIMV2");
  hr = locator->ConnectServer(resource, nullptr, nullptr, nullptr, 0, nullptr,
                              nullptr, &services);
  SysFreeString(resource);
  if (FAILED(hr) || services == nullptr) {
    locator->Release();
    if (uninit) CoUninitialize();
    return false;
  }

  CoSetProxyBlanket(services, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                    RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE,
                    nullptr, EOAC_NONE);

  IWbemClassObject* process_class = nullptr;
  BSTR class_name = SysAllocString(L"Win32_Process");
  hr = services->GetObject(class_name, 0, nullptr, &process_class, nullptr);
  if (FAILED(hr) || process_class == nullptr) {
    SysFreeString(class_name);
    services->Release();
    locator->Release();
    if (uninit) CoUninitialize();
    return false;
  }

  IWbemClassObject* in_sig = nullptr;
  BSTR method_name = SysAllocString(L"Create");
  hr = process_class->GetMethod(method_name, 0, &in_sig, nullptr);
  if (FAILED(hr) || in_sig == nullptr) {
    SysFreeString(method_name);
    SysFreeString(class_name);
    process_class->Release();
    services->Release();
    locator->Release();
    if (uninit) CoUninitialize();
    return false;
  }

  IWbemClassObject* in_params = nullptr;
  hr = in_sig->SpawnInstance(0, &in_params);
  if (FAILED(hr) || in_params == nullptr) {
    in_sig->Release();
    SysFreeString(method_name);
    SysFreeString(class_name);
    process_class->Release();
    services->Release();
    locator->Release();
    if (uninit) CoUninitialize();
    return false;
  }

  VARIANT var_cmd;
  VariantInit(&var_cmd);
  var_cmd.vt = VT_BSTR;
  var_cmd.bstrVal = SysAllocString(command_line.c_str());
  hr = in_params->Put(L"CommandLine", 0, &var_cmd, 0);
  VariantClear(&var_cmd);
  if (FAILED(hr)) {
    in_params->Release();
    in_sig->Release();
    SysFreeString(method_name);
    SysFreeString(class_name);
    process_class->Release();
    services->Release();
    locator->Release();
    if (uninit) CoUninitialize();
    return false;
  }

  IWbemClassObject* out_params = nullptr;
  hr = services->ExecMethod(class_name, method_name, 0, nullptr, in_params,
                            &out_params, nullptr);
  in_params->Release();
  in_sig->Release();
  process_class->Release();
  services->Release();
  locator->Release();
  SysFreeString(method_name);
  SysFreeString(class_name);

  bool ok = false;
  if (SUCCEEDED(hr) && out_params != nullptr) {
    VARIANT var_ret;
    VariantInit(&var_ret);
    if (SUCCEEDED(
            out_params->Get(L"ReturnValue", 0, &var_ret, nullptr, nullptr))) {
      ok = (var_ret.vt == VT_I4 && var_ret.lVal == 0) ||
           (var_ret.vt == VT_UI4 && var_ret.ulVal == 0);
    }
    VariantClear(&var_ret);
    if (ok && out_pid != nullptr) {
      VARIANT var_pid;
      VariantInit(&var_pid);
      if (SUCCEEDED(
              out_params->Get(L"ProcessId", 0, &var_pid, nullptr, nullptr))) {
        if (var_pid.vt == VT_I4) {
          *out_pid = static_cast<DWORD>(var_pid.lVal);
        } else if (var_pid.vt == VT_UI4) {
          *out_pid = var_pid.ulVal;
        }
      }
      VariantClear(&var_pid);
    }
    out_params->Release();
  }

  if (uninit) CoUninitialize();
  return ok;
}

}  // namespace

std::wstring WindowsDetachedLauncher::ResolvePowerShellExecutable() {
  wchar_t system_dir[MAX_PATH] = {0};
  UINT len = GetSystemDirectoryW(system_dir, MAX_PATH);
  if (len > 0 && len < MAX_PATH) {
    std::wstring path = std::wstring(system_dir) +
                        L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
      return path;
    }
  }

  wchar_t found[MAX_PATH] = {0};
  DWORD found_len =
      SearchPathW(nullptr, L"powershell.exe", nullptr, MAX_PATH, found, nullptr);
  if (found_len > 0 && found_len < MAX_PATH) {
    return std::wstring(found, found_len);
  }
  return L"";
}

bool WindowsDetachedLauncher::LaunchDetachedUpdaterGuard(
    const std::wstring& script_path) {
  const std::wstring powershell = ResolvePowerShellExecutable();
  if (powershell.empty()) {
    return false;
  }

  const std::wstring parameters =
      L"-NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"" +
      script_path + L"\"";
  const std::wstring command_line = L"\"" + powershell + L"\" " + parameters;
  const DWORD kProbeMs = 150;
  HANDLE process = nullptr;

  // 1. Prefer CreateProcess with CREATE_BREAKAWAY_FROM_JOB so a parent job
  //    that allows breakaway (common for desktop hosts) cannot kill the
  //    guardian when the Flutter process calls ExitProcess.
  if (LaunchViaCreateProcess(powershell, command_line, CREATE_BREAKAWAY_FROM_JOB,
                             &process)) {
    if (WaitForProcessToStayAlive(process, kProbeMs)) {
      CloseHandle(process);
      return true;
    }
    CloseHandle(process);
    process = nullptr;
  }

  // 2. WMI Win32_Process.Create is performed by wmiprvse.exe, so the child
  //    is born outside the current job. This covers KILL_ON_JOB_CLOSE jobs
  //    that do not set JOB_OBJECT_LIMIT_BREAKAWAY_OK.
  DWORD wmi_pid = 0;
  if (LaunchViaWmi(command_line, &wmi_pid) && wmi_pid != 0) {
    HANDLE hp = OpenProcess(SYNCHRONIZE, FALSE, wmi_pid);
    if (!hp) {
      return true;
    }
    const bool alive = WaitForProcessToStayAlive(hp, kProbeMs);
    CloseHandle(hp);
    if (alive) {
      return true;
    }
  }

  // 3. In-job CreateProcess for hosts that are not inside a killing job.
  if (LaunchViaCreateProcess(powershell, command_line, 0, &process)) {
    if (WaitForProcessToStayAlive(process, kProbeMs)) {
      CloseHandle(process);
      return true;
    }
    CloseHandle(process);
    process = nullptr;
  }

  // 4. ShellExecuteEx covers App Paths / quoting edge cases.
  if (LaunchViaShellExecute(powershell, parameters, &process)) {
    if (!process || WaitForProcessToStayAlive(process, kProbeMs)) {
      if (process) CloseHandle(process);
      return true;
    }
    if (process) CloseHandle(process);
  }

  return false;
}

}  // namespace xue_hua_navite_auto_update
