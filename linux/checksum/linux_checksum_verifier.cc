#include "linux_checksum_verifier.h"

#include <glib/gstdio.h>

#include <cstdio>
#include <cstring>

namespace xue_hua_navite_auto_update {

gboolean LinuxChecksumVerifier::VerifyFileSha256(const gchar* file_path,
                                                 const gchar* expected_sha256) {
  if (file_path == nullptr || expected_sha256 == nullptr) {
    return FALSE;
  }

  if (!g_file_test(file_path, G_FILE_TEST_IS_REGULAR)) {
    return FALSE;
  }

  g_autofree gchar* expected_trimmed = g_strstrip(g_strdup(expected_sha256));
  g_autofree gchar* expected_lower = g_ascii_strdown(expected_trimmed, -1);
  if (strlen(expected_lower) != 64) {
    return FALSE;
  }

  FILE* fp = g_fopen(file_path, "rb");
  if (fp == nullptr) {
    return FALSE;
  }

  GChecksum* checksum = g_checksum_new(G_CHECKSUM_SHA256);
  guchar buffer[64 * 1024];
  size_t bytes_read = 0;
  bool read_error = false;

  while ((bytes_read = fread(buffer, 1, sizeof(buffer), fp)) > 0) {
    g_checksum_update(checksum, buffer, static_cast<gssize>(bytes_read));
  }
  if (ferror(fp)) {
    read_error = true;
  }
  fclose(fp);

  if (read_error) {
    g_checksum_free(checksum);
    return FALSE;
  }

  const gchar* actual_hex = g_checksum_get_string(checksum);
  gboolean matched = (g_ascii_strcasecmp(actual_hex, expected_lower) == 0);
  g_checksum_free(checksum);
  return matched;
}

}  // namespace xue_hua_navite_auto_update
