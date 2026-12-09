import AppKit
import Darwin
import FlutterMacOS
import Foundation

/// Prepares and spawns the detached out-of-process macOS updater helper.
final class MacOSUpdaterLauncher {
    static func launch(
        args: [String: Any],
        packagePath: String,
        result: @escaping FlutterResult
    ) {
        let parsed = MacOSInstallRequest.parse(args: args, packagePath: packagePath)
        if let error = parsed.error {
            result(error)
            return
        }
        guard let request = parsed.request else {
            return
        }

        let envInfo = MacOSEnvironmentChecker.checkEnvironment()
        let canAutoUpdate = (envInfo["canAutoUpdate"] as? Bool) ?? false
        if !canAutoUpdate {
            let reason = (envInfo["blockReason"] as? String) ?? "unknown"
            let message = (envInfo["statusMessage"] as? String) ?? "Current environment blocks auto-update."
            result(
                FlutterError(
                    code: "ENVIRONMENT_BLOCKED",
                    message: message,
                    details: reason
                )
            )
            return
        }

        let bundleURL = Bundle.main.bundleURL.standardizedFileURL
        let targetAppPath = bundleURL.path
        let mainPid = ProcessInfo.processInfo.processIdentifier

        // Export current application icon to /tmp so the standalone updater window can display it
        let sessionId = "\(mainPid)_\(Int(Date().timeIntervalSince1970))"
        let iconPath = "/tmp/xue_hua_updater_icon_\(sessionId).tiff"
        if let iconTiff = NSApplication.shared.applicationIconImage.tiffRepresentation {
            try? iconTiff.write(to: URL(fileURLWithPath: iconPath), options: .atomic)
        }

        let configDict: [String: Any] = [
            "mainPid": Int(mainPid),
            "targetAppPath": targetAppPath,
            "packagePath": request.packagePath,
            "packageType": request.packageType,
            "showProgressDialog": request.showProgressDialog,
            "iconPath": iconPath,
            "relaunchArgs": request.relaunchArgs,
            "windowTitle": request.windowTitle,
            "waitingText": request.waitingText,
            "mountingText": request.mountingText,
            "installingText": request.installingText,
            "relaunchingText": request.relaunchingText,
            "rollingBackText": request.rollingBackText,
        ]

        let configPath = "/tmp/xue_hua_updater_config_\(sessionId).json"
        let scriptPath = "/tmp/xue_hua_updater_helper_\(sessionId).swift"
        let launcherPath = "/tmp/xue_hua_updater_launch_\(sessionId).sh"

        do {
            let jsonData = try JSONSerialization.data(withJSONObject: configDict, options: [.prettyPrinted])
            try jsonData.write(to: URL(fileURLWithPath: configPath), options: .atomic)

            let swiftSource = MacOSHelperScriptBuilder.buildSource()
            try swiftSource.write(toFile: scriptPath, atomically: true, encoding: .utf8)

            // Launch the Swift AppKit helper detached from our process group
            let launcherContent = """
            #!/bin/bash
            nohup /usr/bin/swift "\(scriptPath)" "\(configPath)" "\(scriptPath)" "\(launcherPath)" >/tmp/xue_hua_updater_\(sessionId).log 2>&1 &
            """
            try launcherContent.write(toFile: launcherPath, atomically: true, encoding: .utf8)
            chmod(launcherPath, S_IRWXU)

            let task = Process()
            task.executableURL = URL(fileURLWithPath: "/bin/bash")
            task.arguments = [launcherPath]
            try task.run()
        } catch {
            result(
                FlutterError(
                    code: "UPDATER_LAUNCH_FAILED",
                    message: "Failed to prepare or spawn detached macOS updater helper: \(error.localizedDescription)",
                    details: nil
                )
            )
            return
        }

        result(nil)

        if request.exitCurrentApp {
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.15) {
                NSApplication.shared.terminate(nil)
                // Ensure process termination even if a window close delegate delays exit
                DispatchQueue.global().asyncAfter(deadline: .now() + 0.6) {
                    exit(0)
                }
            }
        }
    }
}
