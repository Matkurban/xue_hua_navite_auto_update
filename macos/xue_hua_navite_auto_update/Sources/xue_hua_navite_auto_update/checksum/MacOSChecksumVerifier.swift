import CryptoKit
import Foundation

/// Computes streaming SHA-256 checksums for local installer files on macOS.
final class MacOSChecksumVerifier {
    /// Computes the SHA-256 digest of `filePath` in 64 KB chunks using `CryptoKit`.
    static func verifySha256(filePath: String, expectedHex: String) -> Bool {
        let cleanExpected = expectedHex.trimmingCharacters(in: .whitespacesAndNewlines).lowercased()
        guard cleanExpected.count == 64 else { return false }

        var isDir: ObjCBool = false
        guard FileManager.default.fileExists(atPath: filePath, isDirectory: &isDir),
              !isDir.boolValue,
              let handle = FileHandle(forReadingAtPath: filePath)
        else {
            return false
        }
        defer {
            try? handle.close()
        }

        var hasher = SHA256()
        let chunkSize = 64 * 1024
        do {
            while true {
                let shouldContinue: Bool = try autoreleasepool {
                    guard let data = try handle.read(upToCount: chunkSize), !data.isEmpty else {
                        return false
                    }
                    hasher.update(data: data)
                    return true
                }
                if !shouldContinue {
                    break
                }
            }
        } catch {
            return false
        }

        let digest = hasher.finalize()
        let actualHex = digest.map { String(format: "%02x", $0) }.joined()
        return actualHex == cleanExpected
    }
}
