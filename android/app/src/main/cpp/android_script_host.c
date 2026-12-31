#include "android_script_host.h"
#include "napp_native.h"
#include "nopen_native_context.h"

static np_status invoke(np_context *ctx, const np_api_v1 *api, const np_call_v1 *call,
                        jint operation, uint32_t strings, uint32_t numbers, bool returns_text)
{
    android_script_host *host = nopen_native_host_data(ctx);
    if (!host || !host->invoke) return NP_E_PERMISSION;
    JNIEnv *env = host->env;
    if ((*env)->PushLocalFrame(env, 16) != JNI_OK) return NP_E_CONTEXT;
    np_status status = NP_OK;
    jclass byte_array_type = (*env)->FindClass(env, "[B");
    jobjectArray args = byte_array_type ? (*env)->NewObjectArray(env, (jsize)strings, byte_array_type, NULL) : NULL;
    if (!args) status = NP_E_CONTEXT;
    for (uint32_t i = 0; i < strings && status == NP_OK; i++) {
        const uint8_t *text;
        uint64_t length;
        status = api->text(ctx, call->explicit_args[i], &text, &length);
        if (status != NP_OK) break;
        if (length > 262144u) {
            status = NP_E_RANGE;
            break;
        }
        jbyteArray value = (*env)->NewByteArray(env, (jsize)length);
        if (!value) {
            status = NP_E_CONTEXT;
            break;
        }
        if (length) (*env)->SetByteArrayRegion(env, value, 0, (jsize)length, (const jbyte *)text);
        if (!(*env)->ExceptionCheck(env)) (*env)->SetObjectArrayElement(env, args, (jsize)i, value);
        if ((*env)->ExceptionCheck(env)) status = NP_E_CONTEXT;
    }
    jint options = 0;
    for (uint32_t i = 0; i < numbers && status == NP_OK; i++) {
        uint32_t tag;
        uint64_t bits;
        status = api->inspect(ctx, call->explicit_args[strings + i], &tag, &bits);
        if (status == NP_OK && tag != NP_TAG_INT) status = NP_E_TYPE;
        if (status == NP_OK && bits != 0) options |= 1 << i;
    }
    if (status == NP_OK) {
        jbyteArray answer = (*env)->CallObjectMethod(env, host->callbacks, host->invoke, operation, args, options);
        if ((*env)->ExceptionCheck(env) || !answer) status = NP_E_CONTEXT;
        else {
            jsize length = (*env)->GetArrayLength(env, answer);
            jbyte *value = (*env)->GetByteArrayElements(env, answer, NULL);
            np_token out;
            if (!value) status = NP_E_CONTEXT;
            else {
                status = returns_text ? api->make_text(ctx, (const uint8_t *)value, (uint64_t)length, &out)
                                      : api->scalar(ctx, NP_TAG_INT, length == 1 && value[0] == 1, &out);
                (*env)->ReleaseByteArrayElements(env, answer, value, JNI_ABORT);
                if (status == NP_OK) status = api->emit(ctx, out);
            }
        }
    }
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, NULL);
    return status;
}

static np_status NP_CALL post_notification(np_context *ctx, const np_api_v1 *api, const np_call_v1 *call)
{
    return invoke(ctx, api, call, 0, 4, 2, false);
}
static np_status NP_CALL clear_notification(np_context *ctx, const np_api_v1 *api, const np_call_v1 *call)
{
    return invoke(ctx, api, call, 1, 1, 0, false);
}
static np_status NP_CALL read_private(np_context *ctx, const np_api_v1 *api, const np_call_v1 *call)
{
    return invoke(ctx, api, call, 2, 1, 0, true);
}
static np_status NP_CALL write_private(np_context *ctx, const np_api_v1 *api, const np_call_v1 *call)
{
    return invoke(ctx, api, call, 3, 2, 0, false);
}

#include "android_host_manifest.h"

bool android_script_register(nopen_runtime_t *runtime, android_script_host *host, JNIEnv *env, jobject callbacks)
{
    jclass type = (*env)->GetObjectClass(env, callbacks);
    if (!type) return false;
    jmethodID method = (*env)->GetMethodID(env, type, "androidCall", "(I[[BI)[B");
    (*env)->DeleteLocalRef(env, type);
    if (!method) return false;
    *host = (android_script_host){env, callbacks, method};
    static const np_module_v1 module = {
        sizeof(np_module_v1), 1, 1, sizeof(android_exports) / sizeof(*android_exports),
        android_manifest, sizeof(android_manifest), android_exports
    };
    return nopen_embed_register_native(runtime, "nopen.android", &module, host);
}
