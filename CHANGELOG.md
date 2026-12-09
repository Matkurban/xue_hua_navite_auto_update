## 1.1.0

* **macOS (`Swift`)**:
  * Fixed a crash in `verifySha256` when given a directory path or encountering I/O errors by validating regular file type first and switching from `FileHandle.readData(ofLength:)` to throwing `FileHandle.read(upToCount:)`.
  * Fixed `installAndRelaunch` to reject directories with `PACKAGE_NOT_FOUND` and strictly validate explicit `packageType` instead of letting file extensions override mismatched types.
  * Fixed a DMG volume mount leak in the standalone updater helper when a mounted `.dmg` contains no `.app` bundle.
  * Fixed a 64 KB stdout/stderr pipe deadlock in the standalone updater helper's `runCommand` by draining both pipes concurrently via `DispatchGroup` before `waitUntilExit()`.
  * Refactored native Swift sources into layered one-type-per-file modules (`environment/`, `checksum/`, `updater/`).
* **Windows (`C++ Win32 API`)**:
  * Fixed a COM reference count leak in WMI process launching when `CoInitializeEx` returns `S_FALSE`.
  * Moved `verifyPackageChecksum` execution off the Flutter UI thread onto a background worker thread to prevent UI freezes on large installers.
  * Added explicit `packageType`/`.exe` validation (`UNSUPPORTED_PACKAGE_TYPE`) and MSIX/Microsoft Store sandbox blocking (`ENVIRONMENT_BLOCKED`) in `installAndRelaunch`.
  * Fixed a stack buffer over-read when `%TEMP%` exceeds `MAX_PATH` by dynamically allocating the buffer for `GetTempPathW`.
  * Replaced synchronous `ExitProcess(0)` after `result->Success()` with a delayed exit (`WM_QUIT` + fallback `ExitProcess(0)`) so MethodChannel responses reliably reach Dart.
  * Refactored native C++ sources into layered one-type-per-file modules (`utils/`, `environment/`, `checksum/`, `updater/`).
* **Linux (`C++ / GLib / GTK`)**:
  * Blocked Snap and Flatpak sandbox environments in `installAndRelaunch` with `ENVIRONMENT_BLOCKED`.
  * Fixed a POSIX FIFO deadlock in the generated Zenity progress script by opening the FIFO in read-write mode (`exec 3<>"$FIFO_PATH"`), checking process liveness before writes, and degrading gracefully if `mkfifo` fails.
  * Canonicalized `packagePath` to an absolute path so `apt-get` always treats local `.deb` files as files rather than repository package names, and added `pkexec` elevation with rollback for AppImages in protected directories.
  * Validated regular file type in `verify_file_sha256_linux` and moved `verifyPackageChecksum` off the GTK main thread via `GTask`.
  * Added include guards to `xue_hua_navite_auto_update_plugin_private.h` and refactored native C++ sources into layered one-type-per-file modules (`utils/`, `environment/`, `checksum/`, `updater/`).
* **Example**:
  * Migrated the example app and widget test from deprecated `package:flutter/material.dart` to `package:material_ui/material_ui.dart`.

## 1.0.1

* Shortened the package description to fit pub.dev search-snippet guidelines (60–180 characters).

## 1.0.0

* Initial release of `xue_hua_navite_auto_update` by Matkurban (3496354336@qq.com).
* **macOS (`Swift` + `SPM`)**:
  * Supports `.dmg` and `.pkg` standard installers.
  * Pre-flight environment check (`checkEnvironment`) for read-only `/Volumes/`, Gatekeeper `/AppTranslocation/`, App Sandbox, and `/Applications` write permissions.
  * Detached out-of-process native AppKit progress window (`NSPanel`/`NSWindow`) with 4-stage real-time progress bar, dark mode adaptation, silent DMG mounting (`hdiutil`), code signature verification (`codesign`), atomic backup & rollback (`.app.bak`), on-demand Touch ID / administrator authorization (`osascript`), and automatic relaunch (`open -n`).
* **Windows (`C++ Win32 API`)**:
  * Supports Inno Setup `.exe` installers with dynamic `/SILENT` (native progress window) and `/VERYSILENT` flags.
  * Detached background guardian script/process (`CREATE_NO_WINDOW | DETACHED_PROCESS`) ensuring 100% reliable application relaunch even if `[Run]` is omitted or UAC is cancelled.
  * Native streaming SHA-256 verification via Windows CNG (`BCrypt`).
* **Linux (`C++ GTK3 & Polkit`)**:
  * Supports `.AppImage`, `.deb`, and `.rpm` packages.
  * Out-of-process native progress dialog (`zenity` / `kdialog`) with Polkit (`pkexec`) graphical elevation for `.deb` / `.rpm` and non-root user relaunch.
  * Native streaming SHA-256 verification via GLib `GChecksum`.
