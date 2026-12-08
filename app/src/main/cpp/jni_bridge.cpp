#include <jni.h>
#include <android/native_window_jni.h>
#include <string>
#include "ps2_core.h"

namespace {
Ps2Core gCore;

std::string jstringToStdString(JNIEnv* env, jstring jstr) {
    if (!jstr) return "";
    const char* chars = env->GetStringUTFChars(jstr, nullptr);
    std::string out(chars ? chars : "");
    if (chars) env->ReleaseStringUTFChars(jstr, chars);
    return out;
}
}

extern "C" {

JNIEXPORT jboolean JNICALL
Java_com_yasintetik_ps2hub_NativeBridge_loadBios(JNIEnv* env, jobject, jstring path) {
    return gCore.loadBios(jstringToStdString(env, path)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_yasintetik_ps2hub_NativeBridge_loadGame(JNIEnv* env, jobject, jstring path) {
    return gCore.loadGameImage(jstringToStdString(env, path)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_yasintetik_ps2hub_NativeBridge_updateSettings(
    JNIEnv*, jobject, jint scale, jint fpsCap, jboolean vulkanEnabled, jboolean frameGenEnabled) {
    Ps2Settings s;
    s.internalScale = scale;
    s.fpsCap = fpsCap;
    s.vulkanEnabled = (vulkanEnabled == JNI_TRUE);
    s.frameGenEnabled = (frameGenEnabled == JNI_TRUE);
    gCore.setSettings(s);
}

JNIEXPORT void JNICALL
Java_com_yasintetik_ps2hub_NativeBridge_sendInput(
    JNIEnv*, jobject, jint buttonMask, jfloat lx, jfloat ly) {
    gCore.setVirtualInput(static_cast<uint32_t>(buttonMask), lx, ly);
}

JNIEXPORT jboolean JNICALL
Java_com_yasintetik_ps2hub_NativeBridge_initVulkan(JNIEnv* env, jobject, jobject surface) {
    ANativeWindow* win = surface ? ANativeWindow_fromSurface(env, surface) : nullptr;
    bool ok = gCore.initVulkan(win);
    if (win) ANativeWindow_release(win);
    return ok ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_yasintetik_ps2hub_NativeBridge_presentSurface(JNIEnv* env, jobject, jobject surface) {
    if (!surface) return JNI_FALSE;
    ANativeWindow* win = ANativeWindow_fromSurface(env, surface);
    bool ok = gCore.presentFramebuffer(win);
    if (win) ANativeWindow_release(win);
    return ok ? JNI_TRUE : JNI_FALSE;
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
