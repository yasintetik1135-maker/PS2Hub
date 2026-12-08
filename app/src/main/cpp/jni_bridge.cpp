#include <jni.h>
#include <string>
#include "ps2_core.h"

static Ps2Core gCore;

extern "C" {

JNIEXPORT jboolean JNICALL
Java_com_yasintetik_ps2hub_NativeBridge_loadBios(JNIEnv* env, jobject, jstring path) {
    const char* cstr = env->GetStringUTFChars(path, nullptr);
    bool ok = gCore.loadBios(cstr ? cstr : "");
    if (cstr) env->ReleaseStringUTFChars(path, cstr);
    return ok ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_yasintetik_ps2hub_NativeBridge_loadGame(JNIEnv* env, jobject, jstring path) {
    const char* cstr = env->GetStringUTFChars(path, nullptr);
    bool ok = gCore.loadGameImage(cstr ? cstr : "");
    if (cstr) env->ReleaseStringUTFChars(path, cstr);
    return ok ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_yasintetik_ps2hub_NativeBridge_updateSettings(
    JNIEnv*, jobject, jint scale, jint fpsCap, jboolean vulkan, jboolean frameGen) {
    Ps2Settings s;
    s.internalScale = scale;
    s.fpsCap = fpsCap;
    s.vulkanEnabled = (vulkan == JNI_TRUE);
    s.frameGenEnabled = (frameGen == JNI_TRUE);
    gCore.setSettings(s);
}

JNIEXPORT void JNICALL
Java_com_yasintetik_ps2hub_NativeBridge_sendInput(
    JNIEnv*, jobject, jint mask, jfloat lx, jfloat ly) {
    gCore.setVirtualInput(static_cast<uint32_t>(mask), lx, ly);
}

JNIEXPORT jstring JNICALL
Java_com_yasintetik_ps2hub_NativeBridge_stepFrame(JNIEnv* env, jobject) {
    return env->NewStringUTF(gCore.stepFrame().c_str());
}

JNIEXPORT jstring JNICALL
Java_com_yasintetik_ps2hub_NativeBridge_getStatus(JNIEnv* env, jobject) {
    return env->NewStringUTF(gCore.getStatus().c_str());
}

}
