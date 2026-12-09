import Darwin
import Foundation

/// Inspects the current macOS `.app` bundle location, sandbox state, and
/// parent directory write permissions.
final class MacOSEnvironmentChecker {
    static func checkEnvironment() -> [String: Any] {
        let bundleURL = Bundle.main.bundleURL.standardizedFileURL
        let bundlePath = bundleURL.path
        let executablePath = Bundle.main.executableURL?.standardizedFileURL.path
            ?? ProcessInfo.processInfo.arguments.first
            ?? bundlePath
        let pid = Int(ProcessInfo.processInfo.processIdentifier)
        let env = ProcessInfo.processInfo.environment

        // 1. Check App Sandbox restriction (Mac App Store / Sandboxed builds cannot self-replace)
        if env["APP_SANDBOX_CONTAINER_ID"] != nil {
            return [
                "platform": "macos",
                "executablePath": executablePath,
                "bundlePath": bundlePath,
                "processId": pid,
                "canAutoUpdate": false,
                "requiresElevation": false,
                "blockReason": "runningInSandboxOrStore",
                "statusMessage": "Application is running inside the macOS App Sandbox (APP_SANDBOX_CONTAINER_ID is set). Disable com.apple.security.app-sandbox for direct distribution auto-updates.",
            ]
        }

        // 2. Check Gatekeeper App Translocation randomized read-only path
        if bundlePath.contains("/AppTranslocation/") || executablePath.contains("/AppTranslocation/") {
            return [
                "platform": "macos",
                "executablePath": executablePath,
                "bundlePath": bundlePath,
                "processId": pid,
                "canAutoUpdate": false,
                "requiresElevation": false,
                "blockReason": "runningInAppTranslocation",
                "statusMessage": "Application is running under Gatekeeper App Translocation (/AppTranslocation/). Please move the application to /Applications before updating.",
            ]
        }

        // 3. Check if running directly from a mounted read-only disk image (/Volumes/...)
        if bundlePath.hasPrefix("/Volumes/") || executablePath.hasPrefix("/Volumes/") {
            return [
                "platform": "macos",
                "executablePath": executablePath,
                "bundlePath": bundlePath,
                "processId": pid,
                "canAutoUpdate": false,
                "requiresElevation": false,
                "blockReason": "runningOnReadOnlyVolume",
                "statusMessage": "Application is running directly from a mounted volume (/Volumes/). Please drag the application into /Applications first.",
            ]
        }

        // 4. Check whether the parent directory (e.g. /Applications) and the .app bundle
        //    itself are writable by the current user without root elevation.
        let parentDir = bundleURL.deletingLastPathComponent().path
        let parentWritable = access(parentDir, W_OK) == 0
        let bundleWritable = access(bundlePath, W_OK) == 0
        let requiresElevation = !(parentWritable && bundleWritable)

        let statusMessage: String
        if requiresElevation {
            statusMessage = "Ready for auto-update. Administrator authorization (Touch ID / password) will be requested during installation."
        } else {
            statusMessage = "Ready for passwordless in-place auto-update in \(parentDir)."
        }

        return [
            "platform": "macos",
            "executablePath": executablePath,
            "bundlePath": bundlePath,
            "processId": pid,
            "canAutoUpdate": true,
            "requiresElevation": requiresElevation,
            "blockReason": "none",
            "statusMessage": statusMessage,
        ]
    }
}
