import FlutterMacOS
import Foundation

/// Validated install-and-relaunch request parameters for macOS.
struct MacOSInstallRequest {
    let packagePath: String
    let packageType: String
    let showProgressDialog: Bool
    let exitCurrentApp: Bool
    let relaunchArgs: [String]
    let windowTitle: String
    let waitingText: String
    let mountingText: String
    let installingText: String
    let relaunchingText: String
    let rollingBackText: String

    static func parse(
        args: [String: Any],
        packagePath: String
    ) -> (request: MacOSInstallRequest?, error: FlutterError?) {
        var isDir: ObjCBool = false
        guard FileManager.default.fileExists(atPath: packagePath, isDirectory: &isDir),
              !isDir.boolValue
        else {
            return (
                nil,
                FlutterError(
                    code: "PACKAGE_NOT_FOUND",
                    message: "Installer package does not exist at path: \(packagePath)",
                    details: nil
                )
            )
        }

        let rawType = (args["packageType"] as? String)?
            .trimmingCharacters(in: .whitespacesAndNewlines)
            .lowercased() ?? ""

        let packageType: String
        if !rawType.isEmpty {
            if rawType == "dmg" || rawType == "pkg" {
                packageType = rawType
            } else {
                return (
                    nil,
                    FlutterError(
                        code: "UNSUPPORTED_PACKAGE_TYPE",
                        message: "macOS only supports .dmg and .pkg packages. Got packageType: \(rawType)",
                        details: nil
                    )
                )
            }
        } else {
            let lowerPath = packagePath.lowercased()
            if lowerPath.hasSuffix(".dmg") {
                packageType = "dmg"
            } else if lowerPath.hasSuffix(".pkg") {
                packageType = "pkg"
            } else {
                return (
                    nil,
                    FlutterError(
                        code: "UNSUPPORTED_PACKAGE_TYPE",
                        message: "macOS only supports .dmg and .pkg packages. Got: \(packagePath)",
                        details: nil
                    )
                )
            }
        }

        let showProgressDialog = (args["showProgressDialog"] as? Bool) ?? true
        let exitCurrentApp = (args["exitCurrentApp"] as? Bool) ?? true
        let relaunchArgs = (args["relaunchArgs"] as? [String]) ?? []
        let stringsMap = (args["strings"] as? [String: String]) ?? [:]

        let request = MacOSInstallRequest(
            packagePath: URL(fileURLWithPath: packagePath).standardizedFileURL.path,
            packageType: packageType,
            showProgressDialog: showProgressDialog,
            exitCurrentApp: exitCurrentApp,
            relaunchArgs: relaunchArgs,
            windowTitle: stringsMap["windowTitle"] ?? "正在更新应用",
            waitingText: stringsMap["waitingForAppExitText"] ?? "正在等待主程序安全关闭...",
            mountingText: stringsMap["mountingPackageText"] ?? "正在静默挂载并校验更新包签名...",
            installingText: stringsMap["installingUpdateText"] ?? "正在安装新版本应用...",
            relaunchingText: stringsMap["relaunchingText"] ?? "更新完成，正在重新启动应用...",
            rollingBackText: stringsMap["rollingBackText"] ?? "更新已取消或失败，正在回滚并恢复旧版本..."
        )
        return (request, nil)
    }
}
