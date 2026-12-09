#include "include/xue_hua_navite_auto_update/xue_hua_navite_auto_update_plugin.h"

#include <flutter_linux/flutter_linux.h>
#include <gio/gio.h>
#include <glib.h>

#include <cstring>
#include <string>

#include "checksum/linux_checksum_task_data.h"
#include "checksum/linux_checksum_verifier.h"
#include "environment/linux_environment_checker.h"
#include "updater/linux_updater_launcher.h"
#include "utils/linux_shell_utils.h"
#include "xue_hua_navite_auto_update_plugin_private.h"

#define XUE_HUA_NAVITE_AUTO_UPDATE_PLUGIN(obj) \
  (G_TYPE_CHECK_INSTANCE_CAST((obj), xue_hua_navite_auto_update_plugin_get_type(), \
                              XueHuaNaviteAutoUpdatePlugin))

struct _XueHuaNaviteAutoUpdatePlugin {
  GObject parent_instance;
};

G_DEFINE_TYPE(XueHuaNaviteAutoUpdatePlugin,
              xue_hua_navite_auto_update_plugin,
              g_object_get_type())

FlMethodResponse* handle_check_environment() {
  return xue_hua_navite_auto_update::LinuxEnvironmentChecker::
      CheckEnvironment();
}

gboolean verify_file_sha256_linux(const gchar* file_path,
                                  const gchar* expected_sha256) {
  return xue_hua_navite_auto_update::LinuxChecksumVerifier::VerifyFileSha256(
      file_path, expected_sha256);
}

static void destroy_checksum_task_data(gpointer raw) {
  auto* data =
      static_cast<xue_hua_navite_auto_update::LinuxChecksumTaskData*>(raw);
  if (data != nullptr) {
    if (data->method_call != nullptr) {
      g_object_unref(data->method_call);
    }
    delete data;
  }
}

static void verify_checksum_task_thread_func(GTask* task,
                                             gpointer source_object,
                                             gpointer task_data,
                                             GCancellable* cancellable) {
  auto* data = static_cast<xue_hua_navite_auto_update::LinuxChecksumTaskData*>(
      task_data);
  const gboolean matched = verify_file_sha256_linux(
      data->file_path.c_str(), data->expected_sha256.c_str());
  g_task_return_boolean(task, matched);
}

static void verify_checksum_task_completed_cb(GObject* source_object,
                                              GAsyncResult* res,
                                              gpointer user_data) {
  GTask* task = G_TASK(res);
  auto* data = static_cast<xue_hua_navite_auto_update::LinuxChecksumTaskData*>(
      g_task_get_task_data(task));
  const gboolean matched = g_task_propagate_boolean(task, nullptr);

  g_autoptr(FlValue) res_val = fl_value_new_bool(matched);
  g_autoptr(FlMethodResponse) response =
      FL_METHOD_RESPONSE(fl_method_success_response_new(res_val));
  fl_method_call_respond(data->method_call, response, nullptr);
}

// Called when a method call is received from Flutter.
static void xue_hua_navite_auto_update_plugin_handle_method_call(
    XueHuaNaviteAutoUpdatePlugin* self,
    FlMethodCall* method_call) {
  g_autoptr(FlMethodResponse) response = nullptr;

  const gchar* method = fl_method_call_get_name(method_call);
  FlValue* args = fl_method_call_get_args(method_call);

  if (strcmp(method, "checkEnvironment") == 0) {
    response = handle_check_environment();
  } else if (strcmp(method, "verifyPackageChecksum") == 0) {
    std::string file_path =
        xue_hua_navite_auto_update::LinuxShellUtils::LookupStringField(
            args, "filePath", "");
    std::string expected_sha256 =
        xue_hua_navite_auto_update::LinuxShellUtils::LookupStringField(
            args, "expectedSha256", "");
    if (file_path.empty() || expected_sha256.empty()) {
      response = FL_METHOD_RESPONSE(fl_method_error_response_new(
          "INVALID_ARGUMENTS", "filePath and expectedSha256 are required.",
          nullptr));
    } else {
      auto* task_data = new xue_hua_navite_auto_update::LinuxChecksumTaskData{
          file_path, expected_sha256, FL_METHOD_CALL(g_object_ref(method_call))};
      GTask* task = g_task_new(self, nullptr, verify_checksum_task_completed_cb,
                               nullptr);
      g_task_set_task_data(task, task_data, destroy_checksum_task_data);
      g_task_run_in_thread(task, verify_checksum_task_thread_func);
      g_object_unref(task);
      return;
    }
  } else if (strcmp(method, "installAndRelaunch") == 0) {
    response = xue_hua_navite_auto_update::LinuxUpdaterLauncher::
        HandleInstallAndRelaunch(args);
  } else {
    response = FL_METHOD_RESPONSE(fl_method_not_implemented_response_new());
  }

  fl_method_call_respond(method_call, response, nullptr);
}

static void xue_hua_navite_auto_update_plugin_dispose(GObject* object) {
  G_OBJECT_CLASS(xue_hua_navite_auto_update_plugin_parent_class)->dispose(object);
}

static void xue_hua_navite_auto_update_plugin_class_init(
    XueHuaNaviteAutoUpdatePluginClass* klass) {
  G_OBJECT_CLASS(klass)->dispose = xue_hua_navite_auto_update_plugin_dispose;
}

static void xue_hua_navite_auto_update_plugin_init(
    XueHuaNaviteAutoUpdatePlugin* self) {}

static void method_call_cb(FlMethodChannel* channel,
                           FlMethodCall* method_call,
                           gpointer user_data) {
  XueHuaNaviteAutoUpdatePlugin* plugin =
      XUE_HUA_NAVITE_AUTO_UPDATE_PLUGIN(user_data);
  xue_hua_navite_auto_update_plugin_handle_method_call(plugin, method_call);
}

void xue_hua_navite_auto_update_plugin_register_with_registrar(
    FlPluginRegistrar* registrar) {
  XueHuaNaviteAutoUpdatePlugin* plugin = XUE_HUA_NAVITE_AUTO_UPDATE_PLUGIN(
      g_object_new(xue_hua_navite_auto_update_plugin_get_type(), nullptr));

  g_autoptr(FlStandardMethodCodec) codec = fl_standard_method_codec_new();
  g_autoptr(FlMethodChannel) channel =
      fl_method_channel_new(fl_plugin_registrar_get_messenger(registrar),
                            "xue_hua_navite_auto_update",
                            FL_METHOD_CODEC(codec));
  fl_method_channel_set_method_call_handler(
      channel, method_call_cb, g_object_ref(plugin), g_object_unref);

  g_object_unref(plugin);
}
