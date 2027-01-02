#include <mod/amlmod.h>
#include <mod/config.h>
#include <android/log.h>
#include <stdint.h>

MYMODCFG(net.ali.drawdist, DrawDist, 1.1, Ali)

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "DrawDist", __VA_ARGS__)

static const float LEVELS[] = { 1.0f, 1.4f, 2.0f, 3.0f };
static const char* NAMES[] = { "Normal", "Low", "Medium", "High" };
static int level = 2;

static float* pLodScale = nullptr;
static void (*orgConstruct)() = nullptr;
static void* (*orgFar)(void*, float) = nullptr;
static void* (*orgFog)(void*, float) = nullptr;

// дальность объектов: меняем только на время сбора списка
static void hkConstruct()
{
    const float saved = *pLodScale;
    *pLodScale = saved * LEVELS[level];
    orgConstruct();
    *pLodScale = saved;
}
// дальняя граница камеры и туман: без этого с высоты ничего не видно
// Игра может прочитать уже увеличенное значение и поставить его снова:
// второй раз не умножаем, иначе дальность растёт каждый кадр.
struct Seen { float in, out; };
static float Scale(Seen* s, float d)
{
    for (int i = 0; i < 4; i++) if (d == s[i].out) return d;
    for (int i = 3; i > 0; i--) s[i] = s[i-1];
    s[0] = { d, d * LEVELS[level] };
    return s[0].out;
}
static Seen farSeen[4], fogSeen[4];
static void* hkFar(void* cam, float d) { return orgFar(cam, Scale(farSeen, d)); }
static void* hkFog(void* cam, float d) { return orgFog(cam, Scale(fogSeen, d)); }

// начало интерфейса SAUtils, порядок функций менять нельзя
class ISAUtils
{
public:
    virtual uintptr_t IsFLALoaded() = 0;
    virtual int AddSettingsItem(unsigned char, const char*, int, int, int, void (*)(int, int, void*), bool, void*) = 0;
    virtual int ValueOfSettingsItem(int) = 0;
    virtual int AddClickableItem(unsigned char type, const char* name, int init, int min, int max, const char** names, void (*fn)(int, int, void*)) = 0;
};

static void Changed(int, int v, void*)
{
    level = v < 0 ? 0 : v > 3 ? 3 : v;
    cfg->Bind("Level", 2)->SetInt(level);
    cfg->Save();
    for (int i = 0; i < 4; i++) farSeen[i] = fogSeen[i] = { 0, 0 };
}

extern "C" void OnAllModsLoaded()
{
    ISAUtils* utils = (ISAUtils*)GetInterface("SAUtils");
    if (utils) utils->AddClickableItem(5, "Draw Distance", level, 0, 3, NAMES, Changed);
}

ON_MOD_LOAD()
{
    level = cfg->Bind("Level", 2)->GetInt();
    if (level < 0 || level > 3) level = 2;
    cfg->Save();

    void* game = aml->GetLibHandle("libGTASA.so");
    if (!game) { LOG("libGTASA.so not found"); return; }

    pLodScale = (float*)aml->GetSym(game, "_ZN9CRenderer15ms_lodDistScaleE");
    void* fn = (void*)aml->GetSym(game, "_ZN9CRenderer19ConstructRenderListEv");
    if (pLodScale && fn) aml->Hook(fn, (void*)hkConstruct, (void**)&orgConstruct);

    void* farFn = (void*)aml->GetSym(game, "_Z23RwCameraSetFarClipPlaneP8RwCameraf");
    void* fogFn = (void*)aml->GetSym(game, "_Z22RwCameraSetFogDistanceP8RwCameraf");
    if (farFn) aml->Hook(farFn, (void*)hkFar, (void**)&orgFar);
    if (fogFn) aml->Hook(fogFn, (void*)hkFog, (void**)&orgFog);
    LOG("loaded: objects %d far %d fog %d", fn != 0, farFn != 0, fogFn != 0);
}
