#include <android/native_window_jni.h>
#include <jni.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "nopenui/android.h"
#include "nopenui/modern.h"
#include "nopen_os_api1.h"
#include "nopen_host_api1.h"
#include "nopen_net_api35.h"
#include "nopen_script_api1.h"
#include "nopen_script_api2.h"
#include "nopen_script_api35.h"
#include "android_script_host.h"

extern bool npa_tls_android_jni_init(JavaVM *vm, JNIEnv *env);

typedef struct {
    nui_document *document;
    nui_android *renderer;
    android_script_host script;
    npa_system_host *sys_host;
    nopen_api_ctx_t *api_ctx;
    jobject callbacks;
    JNIEnv *env;
} topluyo_android_doc;

static topluyo_android_doc *from_handle(jlong handle)
{
    return (topluyo_android_doc *)(intptr_t)handle;
}

static npa_status authorize_topluyo(void *user, npa_service svc)
{
    (void)user;
    (void)svc;
    return NPA_OK;
}

static void close_doc(JNIEnv *env, topluyo_android_doc *host)
{
    if (!host) return;
    nui_android_destroy(host->renderer);
    nui_document_close(host->document);
    if (host->api_ctx) npa_destroy(host->api_ctx);
    if (host->sys_host) npa_system_host_destroy(host->sys_host);
    if (host->callbacks) (*env)->DeleteGlobalRef(env, host->callbacks);
    free(host);
}

static bool configure_doc(nopen_runtime_t *runtime, void *context)
{
    topluyo_android_doc *host = context;
    if (!host->callbacks) return false;
    if (!nopen_embed_allow_policy(runtime, "android", "bildirim", 1) ||
        !android_script_register(runtime, &host->script, host->env, host->callbacks))
        return false;
    if (!host->api_ctx) {
        npa_host base = {0};
        if (npa_system_host_create(NULL, NULL, false, &host->sys_host, &base) != NPA_OK)
            return false;
        base.authorize = authorize_topluyo;
        host->api_ctx = npa_create(&base, 0, NULL, 0);
        if (!host->api_ctx) return false;
        npa_net_config cfg = {0};
        if (npa_net_configure(host->api_ctx, &cfg) != NPA_OK) return false;
        const char *allow_hosts[] = {"topluyo.com", "*.topluyo.com"};
        for (size_t i = 0; i < 2; i++) {
            npa_net_allow_rule rule = {
                .host_pattern = {allow_hosts[i], strlen(allow_hosts[i])},
                .port_min = 443,
                .port_max = 443,
                .protocols = NPA_NET_PROTO_HTTPS | NPA_NET_PROTO_WSS,
            };
            if (npa_net_allow(host->api_ctx, rule) != NPA_OK) return false;
        }
    }
    return nopen_embed_allow_policy(runtime, "os", "ag", 3) &&
        npa_script_register(host->api_ctx, runtime) &&
        npa2_script_register(host->api_ctx, runtime) &&
        npa35_script_register(host->api_ctx, runtime);
}

static nui_document_package copy_pkg(JNIEnv *env, jbyteArray value)
{
    if (!value) return (nui_document_package){0};
    jsize length = (*env)->GetArrayLength(env, value);
    if (length <= 0) return (nui_document_package){0};
    uint8_t *bytes = malloc((size_t)length);
    if (!bytes) return (nui_document_package){0};
    (*env)->GetByteArrayRegion(env, value, 0, length, (jbyte *)bytes);
    return (nui_document_package){bytes, (size_t)length};
}

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *reserved)
{
    (void)reserved;
    JNIEnv *env = NULL;
    if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK || !env)
        return JNI_ERR;
    if (!npa_tls_android_jni_init(vm, env))
        return JNI_ERR;
    return JNI_VERSION_1_6;
}

JNIEXPORT jlong JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_open(JNIEnv *env, jobject target, jbyteArray app,
                                                        jobjectArray libraries, jobject callbacks)
{
    (void)target;
    jsize count = (*env)->GetArrayLength(env, libraries);
    if (count < 1 || count > 64) return 0;
    nui_document_package main_pkg = copy_pkg(env, app);
    nui_document_package deps[64] = {{0}};
    for (jsize i = 0; i < count && !(*env)->ExceptionCheck(env); i++) {
        jbyteArray lib = (*env)->GetObjectArrayElement(env, libraries, i);
        deps[i] = copy_pkg(env, lib);
        if (lib) (*env)->DeleteLocalRef(env, lib);
    }
    topluyo_android_doc *host = NULL;
    if (!(*env)->ExceptionCheck(env)) host = calloc(1, sizeof(*host));
    if (host) {
        host->env = env;
        if (callbacks) host->callbacks = (*env)->NewGlobalRef(env, callbacks);
    }
    bool ready = host && host->callbacks &&
        nui_document_open_hosted(main_pkg, deps, (size_t)count, configure_doc, host,
                                 &host->document, NULL, 0) == NUI_OK;
    for (jsize i = 0; i < count; i++) free((void *)deps[i].bytes);
    free((void *)main_pkg.bytes);
    if (ready) {
        ready = nui_android_create(host->document, "/system/fonts/Roboto-Regular.ttf", &host->renderer) == VK_SUCCESS ||
            nui_android_create(host->document, "/system/fonts/Roboto-Regular.otf", &host->renderer) == VK_SUCCESS;
    }
    if (ready) return (jlong)(intptr_t)host;
    close_doc(env, host);
    return 0;
}

JNIEXPORT jint JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_surface(JNIEnv *env, jobject target, jlong handle,
                                                           jobject surface, jint width, jint height, jfloat density)
{
    (void)target;
    ANativeWindow *window = surface ? ANativeWindow_fromSurface(env, surface) : NULL;
    if (surface && !window) return VK_ERROR_SURFACE_LOST_KHR;
    VkResult result = nui_android_surface(from_handle(handle)->renderer, window,
                                          (uint32_t)width, (uint32_t)height, density);
    if (window) ANativeWindow_release(window);
    return result;
}

JNIEXPORT jlong JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_frame(JNIEnv *env, jobject target, jlong handle, jlong time)
{
    (void)env;
    (void)target;
    uint32_t delay;
    VkResult result = nui_android_frame(from_handle(handle)->renderer, (uint64_t)time, &delay);
    return result == VK_SUCCESS ? (jlong)delay : (jlong)result;
}

JNIEXPORT jint JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_input(JNIEnv *env, jobject target, jlong handle, jint action,
                                                         jfloat x, jfloat y, jint key, jbyteArray text)
{
    (void)target;
    topluyo_android_doc *host = from_handle(handle);
    jsize length = text ? (*env)->GetArrayLength(env, text) : 0;
    if (length > (jsize)NUI_TEXT_LIMIT) return -1;
    char data[NUI_TEXT_LIMIT];
    if (length) (*env)->GetByteArrayRegion(env, text, 0, length, (jbyte *)data);
    if ((*env)->ExceptionCheck(env)) return -1;
    const nui_input input = {
        .action = (nui_action)action, .x = x, .y = y, .key = (uint32_t)key,
        .text = text ? data : NULL, .text_bytes = (uint32_t)length
    };
    if (nui_document_input(host->document, &input) != NUI_OK) return -1;
    nui_context *ui = nui_document_ui(host->document);
    nui_kind kind;
    nui_handle focus = nui_focused(ui);
    return focus && nui_get_kind(ui, focus, &kind) == NUI_OK && kind == NUI_TEXTBOX;
}

JNIEXPORT void JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_scroll(JNIEnv *env, jobject target, jlong handle,
                                                          jfloat x, jfloat y, jfloat delta)
{
    (void)env;
    (void)target;
    nui_scroll(nui_document_ui(from_handle(handle)->document), x, y, delta);
}

JNIEXPORT void JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_close(JNIEnv *env, jobject target, jlong handle)
{
    (void)target;
    close_doc(env, from_handle(handle));
}
