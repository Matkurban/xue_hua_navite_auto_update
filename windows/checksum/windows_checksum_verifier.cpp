#include "windows_checksum_verifier.h"

#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include "../utils/windows_string_utils.h"

#ifndef NT_SUCCESS
#define NT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)
#endif

namespace xue_hua_navite_auto_update {

bool WindowsChecksumVerifier::VerifyFileSha256(
    const std::wstring& file_path, const std::string& expected_hex) {
  std::string clean_expected = WindowsStringUtils::ToLowerAscii(expected_hex);
  clean_expected.erase(
      std::remove_if(clean_expected.begin(), clean_expected.end(),
                     [](unsigned char c) { return std::isspace(c); }),
      clean_expected.end());
  if (clean_expected.size() != 64) {
    return false;
  }

  HANDLE hFile = CreateFileW(file_path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                             nullptr, OPEN_EXISTING,
                             FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  if (hFile == INVALID_HANDLE_VALUE) {
    return false;
  }

  BCRYPT_ALG_HANDLE hAlg = nullptr;
  BCRYPT_HASH_HANDLE hHash = nullptr;
  bool success = false;

  do {
    if (!NT_SUCCESS(BCryptOpenAlgorithmProvider(
            &hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0))) {
      break;
    }
    DWORD hash_obj_size = 0;
    DWORD cb_data = 0;
    if (!NT_SUCCESS(BCryptGetProperty(
            hAlg, BCRYPT_OBJECT_LENGTH,
            reinterpret_cast<PUCHAR>(&hash_obj_size), sizeof(DWORD), &cb_data,
            0))) {
      break;
    }
    std::vector<UCHAR> hash_obj(hash_obj_size);
    if (!NT_SUCCESS(BCryptCreateHash(hAlg, &hHash, hash_obj.data(),
                                     hash_obj_size, nullptr, 0, 0))) {
      break;
    }

    std::vector<UCHAR> buffer(64 * 1024);
    DWORD bytes_read = 0;
    bool read_ok = true;
    while (true) {
      if (!ReadFile(hFile, buffer.data(), static_cast<DWORD>(buffer.size()),
                    &bytes_read, nullptr)) {
        read_ok = false;
        break;
      }
      if (bytes_read == 0) break;
      if (!NT_SUCCESS(BCryptHashData(hHash, buffer.data(), bytes_read, 0))) {
        read_ok = false;
        break;
      }
    }
    if (!read_ok) break;

    UCHAR digest[32] = {0};
    if (!NT_SUCCESS(BCryptFinishHash(hHash, digest, sizeof(digest), 0))) {
      break;
    }

    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (size_t i = 0; i < 32; ++i) {
      oss << std::setw(2) << static_cast<int>(digest[i]);
    }
    success = (oss.str() == clean_expected);
  } while (false);

  if (hHash) BCryptDestroyHash(hHash);
  if (hAlg) BCryptCloseAlgorithmProvider(hAlg, 0);
  CloseHandle(hFile);
  return success;
}

}  // namespace xue_hua_navite_auto_update
