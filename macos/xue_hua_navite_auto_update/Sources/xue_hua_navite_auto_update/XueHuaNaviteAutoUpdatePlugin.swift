import FlutterMacOS
import Foundation

/// macOS native implementation of `xue_hua_navite_auto_update`.
///
/// Supports:
/// - Environment pre-flight checks (`checkEnvironment`) detecting read-only mounted
///   volumes (`/Volumes/`), Gatekeeper App Translocation (`/AppTranslocation/`),
///   App Sandbox restriction, and parent directory write permissions.
/// - Streaming SHA-256 checksum verification (`verifyPackageChecksum`) using
///   Apple `CryptoKit.SHA256`.
/// - Out-of-process native update progress UI & installer (`installAndRelaunch`)
///   for `.dmg` and `.pkg` packages with silent `hdiutil` mounting, `codesign`
///   verification, `.app.bak` backup & rollback, on-demand Touch ID / password
///   elevation (`osascript`), and automatic relaunch via `/usr/bin/open -n`.
public class XueHuaNaviteAutoUpdatePlugin: NSObject, FlutterPlugin {
    private static let channelName = "xue_hua_navite_auto_update"

    public static func register(with registrar: FlutterPluginRegistrar) {
        let channel = FlutterMethodChannel(
            name: channelName,
            binaryMessenger: registrar.messenger
        )
        let instance = XueHuaNaviteAutoUpdatePlugin()
        registrar.addMethodCallDelegate(instance, channel: channel)
    }

    public func handle(_ call: FlutterMethodCall, result: @escaping FlutterResult) {
        switch call.method {
        case "checkEnvironment":
            result(checkEnvironment())

        case "verifyPackageChecksum":
            guard let args = call.arguments as? [String: Any],
                  let filePath = args["filePath"] as? String,
                  let expectedSha256 = args["expectedSha256"] as? String
            else {
                result(
                    FlutterError(
                        code: "INVALID_ARGUMENTS",
                        message: "filePath and expectedSha256 are required.",
                        details: nil
                    )
                )
                return
            }
            DispatchQueue.global(qos: .userInitiated).async {
                let matched = Self.verifySha256(filePath: filePath, expectedHex: expectedSha256)
                DispatchQueue.main.async {
                    result(matched)
                }
            }

        case "installAndRelaunch":
            guard let args = call.arguments as? [String: Any],
                  let packagePath = args["packagePath"] as? String
            else {
                result(
                    FlutterError(
                        code: "INVALID_ARGUMENTS",
                        message: "packagePath is required.",
                        details: nil
                    )
                )
                return
            }
            MacOSUpdaterLauncher.launch(args: args, packagePath: packagePath, result: result)

        default:
            result(FlutterMethodNotImplemented)
        }
    }

    // MARK: - 1. Environment Pre-flight Check

    /// Inspects the current macOS `.app` bundle location, sandbox state, and
    /// parent directory write permissions.
    public func checkEnvironment() -> [String: Any] {
        return MacOSEnvironmentChecker.checkEnvironment()
    }

    // MARK: - 2. Streaming SHA-256 Verification

    /// Computes the SHA-256 digest of `filePath` in 64 KB chunks using `CryptoKit`.
    public static func verifySha256(filePath: String, expectedHex: String) -> Bool {
        return MacOSChecksumVerifier.verifySha256(filePath: filePath, expectedHex: expectedHex)
    }

    // MARK: - 3. Standalone Out-of-Process AppKit Progress Helper Source

    /// Returns the complete standalone Swift/AppKit script that runs out-of-process
    /// via `/usr/bin/swift`.
    public static func buildStandaloneSwiftHelperSource() -> String {
        return MacOSHelperScriptBuilder.buildSource()
    }
}
