// SPDX-License-Identifier: GPL-3.0-or-later
#include <jni.h>
#include <android/log.h>
#include <android/native_window_jni.h>
#include <pthread.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "emu_core.h"

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "LightNDS", __VA_ARGS__)
static const size_t MEM_CAP = 80u << 20;   // アリーナ上限 80MB
static const size_t JIT_CACHE = 16u << 20; // 上限の内数。JITコアが init() で確保する
static const long long FRAME_US = 16715;   // 59.83fps

static pthread_mutex_t gWinLock = PTHREAD_MUTEX_INITIALIZER;
static ANativeWindow* gWindow = 0;
static EmuCore* gCore = 0;
static MemoryArena* gArena = 0;
static pthread_t gThread;
static bool gHasThread = false;
static volatile bool gRunning = false, gQuit = false;
static volatile int gSkip = 1;
static volatile uint32_t gInput = 0; // keys:12 | touch:1 | x:8 | y:8

static long long nowUs() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000000LL + t.tv_nsec / 1000;
}

static void present() {
    pthread_mutex_lock(&gWinLock);
    ANativeWindow_Buffer b;
    if (gWindow && ANativeWindow_lock(gWindow, &b, 0) == 0) {
        if (b.format == WINDOW_FORMAT_RGB_565 && b.width >= SCREEN_W && b.height >= SCREEN_H * 2) {
            uint16_t* dst = (uint16_t*)b.bits;
            for (int s = 0; s < 2; ++s) {
                const uint16_t* src = gCore->getFramebuffer(s);
                for (int y = 0; y < SCREEN_H; ++y, dst += b.stride)
                    memcpy(dst, src + y * SCREEN_W, SCREEN_W * 2);
            }
        }
        ANativeWindow_unlockAndPost(gWindow);
    }
    pthread_mutex_unlock(&gWinLock);
}

static void* emuLoop(void*) {
    long long next = nowUs();
    unsigned n = 0;
    while (!gQuit) {
        if (!gRunning) { usleep(20000); next = nowUs(); continue; }
        uint32_t in = gInput;
        gCore->setInput(in & 0xFFF, (in >> 12) & 1, (in >> 13) & 0xFF, (in >> 21) & 0xFF);
        bool render = (n++ % (gSkip + 1)) == 0;
        gCore->runFrame(render);
        if (render) present();
        next += FRAME_US;
        long long wait = next - nowUs();
        if (wait > 0) usleep((useconds_t)wait);
        else if (wait < -100000) next = nowUs(); // 遅れすぎたら追いつこうとしない
    }
    return 0;
}

static void stopCore() {
    if (gHasThread) { gQuit = true; pthread_join(gThread, 0); gHasThread = false; }
    delete gCore; gCore = 0;
    delete gArena; gArena = 0;
}

#define JNI(ret, name) extern "C" JNIEXPORT ret JNICALL Java_com_example_lightnds_MainActivity_##name

JNI(jboolean, nativeLoadRom)(JNIEnv* env, jclass, jstring jpath) {
    stopCore();
    gArena = new MemoryArena(MEM_CAP);
    gCore = createCore();
    CoreConfig cfg = { false, true, JIT_CACHE };
    const char* path = env->GetStringUTFChars(jpath, 0);
    if (!path) { stopCore(); return JNI_FALSE; }
    bool ok = gCore->init(*gArena, cfg) && gCore->loadRom(path);
    env->ReleaseStringUTFChars(jpath, path);
    if (ok) {
        gQuit = false;
        ok = gHasThread = pthread_create(&gThread, 0, emuLoop, 0) == 0;
    }
    LOG("load=%d arena=%u KB", ok, (unsigned)(gArena->used() >> 10));
    if (!ok) stopCore();
    return ok;
}

JNI(void, nativeSetSurface)(JNIEnv* env, jclass, jobject surface) {
    pthread_mutex_lock(&gWinLock);
    if (gWindow) ANativeWindow_release(gWindow);
    gWindow = surface ? ANativeWindow_fromSurface(env, surface) : 0;
    if (gWindow) // 拡大はハードウェアスケーラーに任せる
        ANativeWindow_setBuffersGeometry(gWindow, SCREEN_W, SCREEN_H * 2, WINDOW_FORMAT_RGB_565);
    pthread_mutex_unlock(&gWinLock);
}
JNI(void, nativeSetRunning)(JNIEnv*, jclass, jboolean r) { gRunning = r; }
JNI(void, nativeSetFrameskip)(JNIEnv*, jclass, jint s) { gSkip = s < 0 ? 0 : (s > 3 ? 3 : s); }
JNI(void, nativeSetInput)(JNIEnv*, jclass, jint packed) { gInput = (uint32_t)packed; }
JNI(void, nativeStop)(JNIEnv*, jclass) { stopCore(); }
