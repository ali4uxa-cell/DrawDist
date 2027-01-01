#include <mod/amlmod.h>
#include <android/log.h>

MYMOD(net.ali.drawdist, DrawDist, 1.0, Ali)

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "DrawDist", __VA_ARGS__)

static const float MULT = 1.5f;   // во сколько раз дальше видно объекты
static float* pLodScale = nullptr;
static void (*orgConstruct)() = nullptr;

// меняем дальность только на время сбора списка объектов, потом возвращаем
static void hkConstruct()
{
    const float saved = *pLodScale;
    *pLodScale = saved * MULT;
    orgConstruct();
    *pLodScale = saved;
}

ON_MOD_LOAD()
{
    void* game = aml->GetLibHandle("libGTASA.so");
    if (!game) { LOG("libGTASA.so not found"); return; }

    pLodScale = (float*)aml->GetSym(game, "_ZN9CRenderer15ms_lodDistScaleE");
    void* fn = (void*)aml->GetSym(game, "_ZN9CRenderer19ConstructRenderListEv");
    if (!pLodScale || !fn) { LOG("symbols not found"); return; }

    aml->Hook(fn, (void*)hkConstruct, (void**)&orgConstruct);
    LOG("loaded, x%.1f", MULT);
}
