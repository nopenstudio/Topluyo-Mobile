#include <android/native_window_jni.h>
#include <jni.h>
#include <stdbool.h>
#include <stdio.h>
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
#include "topluyo_cards.h"
#include "internal.h"

extern bool npa_tls_android_jni_init(JavaVM *vm, JNIEnv *env);

typedef struct {
    nui_document *document;
    nui_android *renderer;
    android_script_host script;
    npa_system_host *sys_host;
    nopen_api_ctx_t *api_ctx;
    jobject callbacks;
    jmethodID visual_page;
    jmethodID card_action;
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
        npa_net_config cfg = {.default_timeout_ms = 7000};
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

static void style_page(topluyo_android_doc *host, JNIEnv *env)
{
    if (!host->visual_page) return;
    jstring page = (jstring)(*env)->CallObjectMethod(env, host->callbacks, host->visual_page);
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        return;
    }
    if (!page) return;
    const char *value = (*env)->GetStringUTFChars(env, page, NULL);
    if (value && value[0]) topluyo_style_page(host->document, value + 1, value[0] == '0');
    if (value) (*env)->ReleaseStringUTFChars(env, page, value);
    (*env)->DeleteLocalRef(env, page);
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
        if (callbacks) {
            host->callbacks = (*env)->NewGlobalRef(env, callbacks);
            jclass type = (*env)->GetObjectClass(env, callbacks);
            if (type) {
                host->visual_page = (*env)->GetMethodID(env, type, "visualPage", "()Ljava/lang/String;");
                host->card_action = (*env)->GetMethodID(env, type, "cardAction", "(I[B)Z");
                (*env)->DeleteLocalRef(env, type);
            }
        }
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
    topluyo_android_doc *host = from_handle(handle);
    VkResult result = nui_android_surface(host->renderer, window,
                                          (uint32_t)width, (uint32_t)height, density);
    if (window) ANativeWindow_release(window);
    if (surface && result == VK_SUCCESS) style_page(host, env);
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
    host->script.env = env;
    jsize length = text ? (*env)->GetArrayLength(env, text) : 0;
    if (length > (jsize)NUI_TEXT_LIMIT) return -1;
    char data[NUI_TEXT_LIMIT];
    if (length) (*env)->GetByteArrayRegion(env, text, 0, length, (jbyte *)data);
    if ((*env)->ExceptionCheck(env)) return -1;
    const nui_input input = {
        .action = (nui_action)action, .x = x, .y = y, .key = (uint32_t)key,
        .text = text ? data : NULL, .text_bytes = (uint32_t)length
    };
    char label[NUI_ACCESS_LABEL_LIMIT + 1];
    enum topluyo_card_action card;
    const nui_status status = topluyo_input(host->document, &input, &card, label);
    if (length) memset(data, 0, (size_t)length);
    if (status != NUI_OK) return -1;
    if (host->card_action && card != TOPLUYO_ACTION_NONE && label[0]) {
        const jsize bytes = (jsize)strlen(label);
        jbyteArray value = (*env)->NewByteArray(env, bytes);
        if (!value) return -1;
        (*env)->SetByteArrayRegion(env, value, 0, bytes, (const jbyte *)label);
        const jboolean allowed = (*env)->CallBooleanMethod(env, host->callbacks, host->card_action, card, value);
        (*env)->DeleteLocalRef(env, value);
        if ((*env)->ExceptionCheck(env)) {
            (*env)->ExceptionClear(env);
            return -1;
        }
        if (allowed && topluyo_press(host->document, "Canlı Olay Düğmesi") != NUI_OK) return -1;
    }
    if (action == NUI_POINTER_UP || (action == NUI_KEY_DOWN && key == NUI_KEY_ENTER))
        style_page(host, env);
    nui_context *ui = nui_document_ui(host->document);
    nui_kind kind;
    nui_handle focus = nui_focused(ui);
    return focus && nui_get_kind(ui, focus, &kind) == NUI_OK && kind == NUI_TEXTBOX;
}

static bool named_field(nui_context *ui, nui_handle handle, const char *name)
{
    char label[NUI_ACCESS_LABEL_LIMIT + 1];
    uint32_t length;
    return handle && nui_get_access_label(ui, handle, label, sizeof(label), &length) == NUI_OK &&
        strcmp(label, name) == 0;
}

JNIEXPORT jlong JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_focusInfo(JNIEnv *env, jobject target, jlong handle)
{
    (void)env;
    (void)target;
    nui_context *ui = nui_document_ui(from_handle(handle)->document);
    nui_handle focus = nui_focused(ui);
    nui_kind kind;
    if (!focus || nui_get_kind(ui, focus, &kind) != NUI_OK || kind != NUI_TEXTBOX) return 0;
    const bool secret = named_field(ui, focus, "Oturum Anahtarı") || named_field(ui, focus, "Hesap Parolası");
    const int field_type = secret ? 2 : named_field(ui, focus, "Sunucu Arama") ? 3 : 1;
    return ((jlong)focus << 3) | field_type;
}

JNIEXPORT jbyteArray JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_focusedText(JNIEnv *env, jobject target, jlong handle)
{
    (void)target;
    nui_context *ui = nui_document_ui(from_handle(handle)->document);
    char bytes[NUI_TEXT_LIMIT + 1];
    uint32_t length = 0;
    if (nui_get_text(ui, nui_focused(ui), bytes, sizeof(bytes), &length) != NUI_OK) length = 0;
    jbyteArray result = (*env)->NewByteArray(env, (jsize)length);
    if (result && length) (*env)->SetByteArrayRegion(env, result, 0, (jsize)length, (const jbyte *)bytes);
    memset(bytes, 0, sizeof(bytes));
    return result;
}

struct find_login { nui_context *ui; nui_handle handle, password; };

static void visit_login(void *context, const nui_paint_item_v3 *item)
{
    struct find_login *find = context;
    if (item->base.item.kind == NUI_TEXTBOX && named_field(find->ui, item->handle, "Oturum Anahtarı"))
        find->handle = item->handle;
    if (item->base.item.kind == NUI_TEXTBOX && named_field(find->ui, item->handle, "Hesap Parolası"))
        find->password = item->handle;
}

JNIEXPORT jboolean JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_editText(JNIEnv *env, jobject target, jlong handle,
                                                            jbyteArray text, jboolean edit_login, jlong expected_focus)
{
    (void)target;
    jsize length = (*env)->GetArrayLength(env, text);
    if (length > (jsize)NUI_TEXT_LIMIT) return JNI_FALSE;
    nui_context *ui = nui_document_ui(from_handle(handle)->document);
    nui_handle field = nui_focused(ui);
    if (!edit_login && field != (nui_handle)expected_focus) return JNI_FALSE;
    if (edit_login) {
        struct find_login find = {.ui = ui};
        if (nui_visit_v3(ui, visit_login, &find) != NUI_OK) return JNI_FALSE;
        if (!length && find.password) nui_set_text(ui, find.password, "", 0);
        field = find.handle;
        if (!field && !length) return JNI_TRUE;
    }
    nui_kind kind;
    if (!field || nui_get_kind(ui, field, &kind) != NUI_OK || kind != NUI_TEXTBOX) return JNI_FALSE;
    char bytes[NUI_TEXT_LIMIT + 1] = {0};
    if (length) (*env)->GetByteArrayRegion(env, text, 0, length, (jbyte *)bytes);
    nui_status status = (*env)->ExceptionCheck(env) ? NUI_INVALID :
        nui_set_text(ui, field, bytes, (uint32_t)length);
    if (status == NUI_OK && !edit_login) {
        char label[NUI_ACCESS_LABEL_LIMIT + 1];
        uint32_t length;
        if (nui_get_access_label(ui, field, label, sizeof(label), &length) == NUI_OK && !strcmp(label, "Sunucu Arama"))
            topluyo_search_cards(from_handle(handle)->document);
    }
    memset(bytes, 0, sizeof(bytes));
    return status == NUI_OK;
}

JNIEXPORT void JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_scroll(JNIEnv *env, jobject target, jlong handle,
                                                          jfloat x, jfloat y, jfloat delta)
{
    (void)env;
    (void)target;
    nui_scroll(nui_document_ui(from_handle(handle)->document), x, y, delta);
}

typedef struct {
    nui_context *ui;
    char data[8192];
    size_t length;
} avatar_snapshot;

static void visit_avatar(void *user, const nui_paint_item_v3 *paint)
{
    avatar_snapshot *snapshot = user;
    nui_context *ui = snapshot->ui;
    const uint32_t index = nui_slot(ui, paint->handle);
    if (!index) return;
    const nui_node *node = &ui->nodes[index];
    static const char circular[] = "Topluyo Daire Görsel:";
    static const char square[] = "Topluyo Kare Görsel:";
    const bool circle = !strncmp(node->label, circular, sizeof(circular) - 1);
    if (!circle && strncmp(node->label, square, sizeof(square) - 1)) return;
    const char *id = node->label + (circle ? sizeof(circular) : sizeof(square)) - 1;
    char target[32];
    if (*id) snprintf(target, sizeof(target), "id:%.*s", 19, id);
    const char *title = *id ? target : ui->nodes[node->parent].label;
    if (!*title || strpbrk(title, "\t\r\n")) return;
    const nui_rect b = paint->base.item.bounds, clip = paint->base.item.clip;
    if (clip.width <= 0 || clip.height <= 0) return;
    const float scale = ui->scale;
    const size_t left = sizeof(snapshot->data) - snapshot->length;
    const int used = snprintf(snapshot->data + snapshot->length, left,
        "%d\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%s\n", circle,
        b.x * scale, b.y * scale, b.width * scale, b.height * scale,
        clip.x * scale, clip.y * scale, clip.width * scale, clip.height * scale, title);
    if (used > 0 && (size_t)used < left) snapshot->length += (size_t)used;
}

JNIEXPORT jbyteArray JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_avatarTargets(JNIEnv *env, jobject target, jlong handle)
{
    (void)target;
    avatar_snapshot snapshot = {.ui = nui_document_ui(from_handle(handle)->document)};
    nui_visit_v3(snapshot.ui, visit_avatar, &snapshot);
    jbyteArray result = (*env)->NewByteArray(env, (jsize)snapshot.length);
    if (result && snapshot.length)
        (*env)->SetByteArrayRegion(env, result, 0, (jsize)snapshot.length, (const jbyte *)snapshot.data);
    return result;
}

JNIEXPORT jint JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_bootstrap(JNIEnv *env, jobject target, jlong handle)
{
    (void)target;
    topluyo_android_doc *host = from_handle(handle);
    host->script.env = env;
    const nui_status status = topluyo_press(host->document, "Canlı Olay Düğmesi");
    if (status == NUI_OK) style_page(host, env);
    return (jint)status;
}

JNIEXPORT void JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_powerSave(JNIEnv *env, jobject target, jlong handle, jboolean enabled)
{
    (void)env;
    (void)target;
    nui_power_save(nui_document_ui(from_handle(handle)->document), enabled != JNI_FALSE);
}

JNIEXPORT void JNICALL
Java_studio_nopen_topluyo_ui_NativeTopluyoDocument_close(JNIEnv *env, jobject target, jlong handle)
{
    (void)target;
    close_doc(env, from_handle(handle));
}

/* Separate from the document VM so a quiet socket never blocks input or rendering. */
typedef struct {
    npa_system_host *system;
    nopen_api_ctx_t *api;
    npa_handle network, socket;
} direct_link;

static void direct_link_close(direct_link *link)
{
    if (link->api) {
        if (link->socket) npa_ws_close(link->api, link->socket, 1000, (npa_span){0}, 200);
        if (link->network) npa_close(link->api, link->network);
        npa_destroy(link->api);
    }
    if (link->system) npa_system_host_destroy(link->system);
    free(link);
}

JNIEXPORT jlong JNICALL
Java_studio_nopen_topluyo_runtime_NativeDirectLink_open(JNIEnv *env, jobject instance, jbyteArray secret,
                                                       jlong server, jlong channel)
{
    (void)instance;
    static const char host[] = "topluyo.com";
    static const char url[] = "wss://topluyo.com/!direct";
    const jsize length = (*env)->GetArrayLength(env, secret);
    if (length <= 0 || length > 1024 || server < 0 || channel < 0) return 0;
    direct_link *link = calloc(1, sizeof(*link));
    if (!link) return 0;
    npa_host base = {0};
    if (npa_system_host_create(NULL, NULL, false, &link->system, &base) != NPA_OK) {
        direct_link_close(link);
        return 0;
    }
    base.authorize = authorize_topluyo;
    link->api = npa_create(&base, 0, NULL, 0);
    npa_net_allow_rule rule = {
        .host_pattern = {host, sizeof(host) - 1}, .port_min = 443, .port_max = 443,
        .protocols = NPA_NET_PROTO_WSS,
    };
    if (!link->api || npa_net_allow(link->api, rule) != NPA_OK ||
        npa_open(link->api, NPA_NETWORK, &link->network) != NPA_OK ||
        npa_ws_connect(link->api, link->network, (npa_span){url, sizeof(url) - 1},
                       (npa_span){0}, 5000, &link->socket) != NPA_OK) {
        direct_link_close(link);
        return 0;
    }

    char key[1024];
    (*env)->GetByteArrayRegion(env, secret, 0, length, (jbyte *)key);
    const bool authenticated = !(*env)->ExceptionCheck(env) &&
        npa_ws_send(link->api, link->socket, false, (npa_span){key, (size_t)length}, 3000) == NPA_OK;
    volatile char *wipe = key;
    for (jsize i = 0; i < length; ++i) wipe[i] = 0;
    char scope[48];
    const int count = snprintf(scope, sizeof(scope), "%lld,%lld", (long long)server, (long long)channel);
    if (!authenticated || count <= 0 || (size_t)count >= sizeof(scope) ||
        npa_ws_send(link->api, link->socket, false, (npa_span){scope, (size_t)count}, 1000) != NPA_OK) {
        direct_link_close(link);
        return 0;
    }
    return (jlong)(intptr_t)link;
}

JNIEXPORT jbyteArray JNICALL
Java_studio_nopen_topluyo_runtime_NativeDirectLink_receive(JNIEnv *env, jobject instance, jlong handle)
{
    (void)instance;
    direct_link *link = (direct_link *)(intptr_t)handle;
    npa_ws_event event = NPA_WS_EVENT_TIMEOUT;
    npa_buf data = {0};
    const npa_status status = npa_ws_recv(link->api, link->socket, 400, &event, &data);
    jbyteArray result = NULL;
    if ((status == NPA_OK || status == NPA_EMPTY) && event != NPA_WS_EVENT_CLOSED) {
        const jsize count = event == NPA_WS_EVENT_TEXT && data.len <= 8192 ? (jsize)data.len : 0;
        result = (*env)->NewByteArray(env, count);
        if (result && count) (*env)->SetByteArrayRegion(env, result, 0, count, (const jbyte *)data.data);
    }
    npa_buf_free(&data);
    return result;
}

JNIEXPORT void JNICALL
Java_studio_nopen_topluyo_runtime_NativeDirectLink_close(JNIEnv *env, jobject instance, jlong handle)
{
    (void)env;
    (void)instance;
    direct_link_close((direct_link *)(intptr_t)handle);
}
