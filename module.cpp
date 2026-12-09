#include <jni.h>
#include <android/log.h>
#include <pthread.h>
#include <unistd.h>
#include <cstring>
#include <cmath>
#include "zygisk.hpp"

#define LOG_TAG "StandriseCheat"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

// IL2CPP API (символы из libil2cpp.so)
extern "C" {
    void* il2cpp_domain_get();
    void* il2cpp_domain_assembly_open(void* domain, const char* name);
    void* il2cpp_assembly_get_image(void* assembly);
    void* il2cpp_class_from_name(void* image, const char* namespaze, const char* name);
    void* il2cpp_class_get_method_from_name(void* klass, const char* name, int argsCount);
    void* il2cpp_runtime_invoke(void* method, void* obj, void** params, void** exc);
    void* il2cpp_object_new(void* klass);
    void* il2cpp_thread_attach(void* domain);
}

struct Vector3 { float x, y, z; };
struct Vector2 { float x, y; };
struct Quaternion { float x, y, z, w; };

// СМЕЩЕНИЯ — подставить из dump.cs после дампа
#define OFFSET_TRANSFORM_POS   0x0
#define OFFSET_PLAYER_TRANSFORM 0x0
#define OFFSET_CAMERA_MAIN     0x0

static void* g_image = nullptr;
static void* g_classPlayer = nullptr;
static void* g_classCamera = nullptr;

static bool g_aimEnabled = false;
static bool g_espEnabled = false;

static Vector3 GetPosition(void* transform) {
    if (!transform) return {0, 0, 0};
    if (OFFSET_TRANSFORM_POS == 0x0) return {0, 0, 0};
    return *(Vector3*)((uintptr_t)transform + OFFSET_TRANSFORM_POS);
}

static void* FindLocalPlayer() {
    if (!g_classPlayer) return nullptr;
    // Реализация через il2cpp_runtime_invoke статического метода GetLocalPlayer
    // Требует точного имени метода из dump.cs
    return nullptr;
}

static void* FindBestTarget(Vector3 localPos) {
    if (!g_classPlayer) return nullptr;
    // Итерация по списку игроков, выбор ближайшего врага
    // Требует точных имён методов и смещений из dump.cs
    return nullptr;
}

static void AimbotTick() {
    if (!g_aimEnabled) return;
    void* local = FindLocalPlayer();
    if (!local) return;
    Vector3 localPos = GetPosition(local);
    void* target = FindBestTarget(localPos);
    if (target) {
        // Расчёт yaw/pitch и запись в Transform камеры
        Vector3 tPos = GetPosition(target);
        Vector3 delta = {tPos.x - localPos.x, tPos.y - localPos.y, tPos.z - localPos.z};
        float yaw = atan2f(delta.z, delta.x) * (180.0f / M_PI) - 90.0f;
        float pitch = -atan2f(delta.y, sqrtf(delta.x*delta.x + delta.z*delta.z)) * (180.0f / M_PI);
        LOGI("aim: yaw=%.1f pitch=%.1f", yaw, pitch);
    }
}

static void EspTick() {
    if (!g_espEnabled) return;
    // Проекция врагов в экранные координаты и запись в очередь оверлея
    // Требует Camera.main.WorldToScreenPoint через il2cpp_runtime_invoke
}

static void* CheatThread(void* arg) {
    LOGI("cheat thread start");
    sleep(10); // ждём загрузки IL2CPP

    il2cpp_thread_attach(il2cpp_domain_get());
    void* domain = il2cpp_domain_get();
    if (!domain) { LOGE("no domain"); return nullptr; }

    void* assembly = il2cpp_domain_assembly_open(domain, "Assembly-CSharp");
    if (!assembly) { LOGE("no assembly"); return nullptr; }

    g_image = il2cpp_assembly_get_image(assembly);
    g_classPlayer = il2cpp_class_from_name(g_image, "", "PlayerController");
    g_classCamera = il2cpp_class_from_name(g_image, "UnityEngine", "Camera");

    LOGI("Player=%p Camera=%p", g_classPlayer, g_classCamera);

    while (true) {
        AimbotTick();
        EspTick();
        usleep(16000);
    }
    return nullptr;
}

class StandriseModule : public zygisk::ModuleBase {
public:
    void onLoad(zygisk::Api* api, JNIEnv* env) override {
        this->api = api;
        this->env = env;
    }

    void preAppSpecialize(zygisk::AppSpecializeArgs* args) override {
        if (!args || !args->nice_name) {
            api->setOption(zygisk::Option::FORCE_DENYLIST_UNMOUNT);
            return;
        }
        const char* name = env->GetStringUTFChars(args->nice_name, nullptr);
        bool isTarget = strstr(name, "stand") != nullptr ||
                        strstr(name, "standoff") != nullptr;
        env->ReleaseStringUTFChars(args->nice_name, name);
        if (!isTarget) {
            api->setOption(zygisk::Option::FORCE_DENYLIST_UNMOUNT);
            api->setOption(zygisk::Option::DLCLOSE_MODULE_LIBRARY);
        }
    }

    void postAppSpecialize(const zygisk::AppSpecializeArgs* args) override {
        pthread_t th;
        pthread_create(&th, nullptr, CheatThread, nullptr);
    }

private:
    zygisk::Api* api = nullptr;
    JNIEnv* env = nullptr;
};

REGISTER_ZYGISK_MODULE(StandriseModule)
