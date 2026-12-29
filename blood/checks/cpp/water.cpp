// The engine's own water, played with the script parts/water.py writes: Terrain::setupWater, updateWaterConstants and
// drawWaterGrid. Only the camera, the height map, the shader table and the render queue are stood in for.
// Built with -fno-access-control, and linked leaving out what these calls never reach.
#include "light_manager.h"
#include "Core/ClassManager.h"
#include "Geom/QuadPatch.h"
#include "Geom/Terrain.h"
#include "Geom/TerrainArithmetic.h"
#include "Physics/Heightmap.h"
#include "Physics/HeightmapCluster.h"
#include "RendDX9/Ra/RaStreamDataEditable.h"

namespace Ra = dx9rend::Ra;

static Fake view, classes, cluster, ground;
static Frustum cameraVolume;
static Mat4 cameraPlace, cameraClip;
static float sea;
static unsigned char constants[4096];

static Frustum* viewFrustum(void*) { return &cameraVolume; }
static Mat4* viewMatrix(void*) { return &cameraPlace; }
static Mat4* viewProjection(void*) { return &cameraClip; }
static IBase* heights(void*, const std::string&) { return static_cast<IBase*>(cluster.object()); }
static void* firstHeights(void*) { return ground.object(); }
static float seaLevel(void*) { return sea; }
static float edge(void*) { return 1.0f; }

struct Cell { uint32_t shader, lit; float world[5]; };
static std::vector<Cell> cells;
static std::vector<std::string> shaders;
static std::vector<void*> lightmaps;  // each patch's own, by patch
static dx9rend::RenderQueueEntry* entry;

namespace dice { namespace hfe {
namespace dx9rend {
void* g_renderQueues = nullptr;
void* g_raShaderConstants = nullptr;
double g_waterClock = 0.0;
IRenderView* rendererGetRenderView() { return static_cast<IRenderView*>(view.object()); }
IRenderView* rendererGetRenderViewDup() { return rendererGetRenderView(); }
bool rendererIsExpansionPack() { return false; }
bool cameraIsUnderWater() { return cameraPlace.m[13] < *reinterpret_cast<float*>(constants + 444); }
unsigned char* raShaderConstantsAt(unsigned int offset) { return constants + offset; }
void raShaderConstantsSetUvLevel(float, float, float, float) {}
EngineTexture* raShaderConstantsGetEngineTexture(unsigned int) { return static_cast<EngineTexture*>(deviceObject()); }
static uint32_t shown[2];
void raShaderConstantsSetEngineTexture(unsigned int holder, EngineTexture* texture) {
    shown[holder == 0x1B0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(texture)) - 1;
}
void readStringSetting(const char*, std::string&) {}
RenderQueueEntry* renderEntryPoolAcquire() { return entry; }
void renderQueueAddToSlot(unsigned int, RenderQueueEntry* e) {
    const float* const w = static_cast<Ra::RaObjectParameters*>(e->objectParameters)->world.value;
    Cell c = { 0, 0xFFFFFFFFu, { w[12], w[13], w[14], w[0], w[10] } };
    c.shader = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(e->shader)) - 1;
    void* const lightmap = *reinterpret_cast<void**>(&e->lighting.lightMap.value);
    for (size_t i = 0; i < lightmaps.size(); ++i) if (lightmaps[i] == lightmap) c.lit = static_cast<uint32_t>(i);
    cells.push_back(c);
}
namespace Ra {
// Shaders go by the number parts/water.py gives their names.
RaShader* getShader(RaShaderTable*, const std::string& name, bool) {
    for (size_t i = 0; i < shaders.size(); ++i) if (shaders[i] == name) return reinterpret_cast<RaShader*>(i + 1);
    return nullptr;
}
}
}
}}

extern void* const groundVtable[] asm("_ZTVN4dice3hfe4geom7TerrainE");

static float constant(int at) { float f; std::memcpy(&f, constants + at, 4); return f; }

int main(int argc, char** argv) {
    const int repeat = begin(argc, argv);
    view.answer(&dx9rend::IRenderView::getFrustumPtr, reinterpret_cast<void*>(&viewFrustum));
    view.answer(&dx9rend::IRenderView::getViewMatrixPtr, reinterpret_cast<void*>(&viewMatrix));
    view.answer(&dx9rend::IRenderView::getViewProjectionMatrixPtr, reinterpret_cast<void*>(&viewProjection));
    classes.answer(static_cast<IBase* (ClassManager::*)(const std::string&)>(&ClassManager::getSingleton), reinterpret_cast<void*>(&heights));
    cluster.answer(&world::IHeightmapCluster::getSeaWaterLevel, reinterpret_cast<void*>(&seaLevel));
    cluster.answer(&world::IHeightmapCluster::getPrimaryHeightmap, reinterpret_cast<void*>(&firstHeights));
    ground.answer(&world::IHeightmap::getLowBoundaryX, reinterpret_cast<void*>(&edge));
    ground.answer(&world::IHeightmap::getHighBoundaryX, reinterpret_cast<void*>(&edge));
    ground.answer(&world::IHeightmap::getLowBoundaryZ, reinterpret_cast<void*>(&edge));
    ground.answer(&world::IHeightmap::getHighBoundaryZ, reinterpret_cast<void*>(&edge));
    classManager = reinterpret_cast<decltype(classManager)>(classes.object());
    dx9rend::g_raShaderConstants = constants;
    shaders = { "Water2D", "WaterDistant2D", "WaterSurrounding2D", "Water3D", "WaterHighEnd3D", "WaterDistant3D", "WaterSurrounding3D" };
    entry = static_cast<dx9rend::RenderQueueEntry*>(take(sizeof(dx9rend::RenderQueueEntry)));
    entry->lightArray.lights.value = static_cast<decltype(entry->lightArray.lights.value)>(take(256));
    geom::LightManager* const manager = newManager();
    void** const quietSlots = *static_cast<void***>(deviceObject());

    long long spent = 0;
    unsigned long long asked = 0;
    const uint32_t levels = word();
    for (uint32_t level = 0; level < levels; ++level) {
        geom::Terrain* const t = static_cast<geom::Terrain*>(take(sizeof(geom::Terrain)));
        *reinterpret_cast<void* const**>(t) = groundVtable + 2;
        t->m_materialParameters = static_cast<decltype(t->m_materialParameters)>(take(4096));
        t->m_waterRecord = static_cast<float*>(take(sizeof(geom::TerrainWaterRecord)));
        new (t->m_waterRecord) geom::TerrainWaterRecord();
        t->m_waterEnvMap = static_cast<geom::TerrainEnvMapRecord*>(take(sizeof(geom::TerrainEnvMapRecord)));
        t->m_waterGridGeometry = static_cast<Ra::RaStreamDataEditable*>(take(sizeof(Ra::RaStreamDataEditable)));
        t->m_waterObjectRing = static_cast<unsigned char*>(take(256 * sizeof(Ra::RaObjectParameters)));
        t->m_waterTextureList = new geom::TerrainWaterFrameList();
        t->m_waterQuality = static_cast<int>(word());
        t->m_waterQualityApplied = -2;
        t->m_waterTechniqueMargin = 40.0f;
        t->m_waterTextureList->frameCount = static_cast<int>(word());
        for (int i = 0; i < t->m_waterTextureList->frameCount; ++i)
            t->m_waterTextureList->frames[i] = reinterpret_cast<dx9rend::EngineTexture*>(uintptr_t(i + 1));
        sea = number();
        t->m_waterAnimSpeed = number();
        t->m_waterScroll.x = number();
        t->m_waterScroll.y = number();
        for (int i = 0; i < 3; ++i) t->m_waterRecord[i] = number();
        t->m_waterAlphaHeightMul = number();
        t->m_waterAlphaAdd = number();
        t->m_waterCullHeightOffset = number();
        t->m_patchSize = static_cast<int>(word());
        t->m_primaryWorldScale.x = number();
        t->m_primaryWorldScale.z = number();
        t->m_patchCount = static_cast<int>(word());
        const int patches = t->m_patchCount * t->m_patchCount;
        t->m_patches = static_cast<geom::QuadPatch**>(take(sizeof(void*) * patches));
        lightmaps.clear();
        for (int i = 0; i < patches; ++i) {
            geom::QuadPatch* const patch = static_cast<geom::QuadPatch*>(take(sizeof(geom::QuadPatch)));
            patch->minHeight = number();
            dx9rend::EngineTexture* const lightmap = static_cast<dx9rend::EngineTexture*>(take(sizeof(dx9rend::EngineTexture)));
            void*** const own = static_cast<void***>(take(sizeof(void*)));
            *own = quietSlots;
            lightmap->baseTexture = reinterpret_cast<decltype(lightmap->baseTexture)>(own);
            lightmaps.push_back(own);
            patch->lightmap = lightmap;
            t->m_patches[i] = patch;
        }
        const uint32_t frames = word();
        for (uint32_t frame = 0; frame < frames; ++frame) {
            const uint32_t low = word(), high = word();
            const uint64_t clock = low | uint64_t(high) << 32;
            std::memcpy(&dx9rend::g_waterClock, &clock, 8);
            const float globalTime = static_cast<float>(dx9rend::g_waterClock);
            std::memcpy(constants + 148, &globalTime, 4);
            const float fov = number(), aspect = number(), nearest = number(), farthest = number();
            read(cameraPlace);
            rendmath::frustumSetPerspective(cameraVolume, fov, aspect, nearest, farthest, cameraPlace);
            geom::lm(manager).dynamicShadowsEnabled = word() != 0;
            std::vector<geom::LightShadowRecord>& records = geom::lm(manager).directionalRecords;
            records.clear();
            const uint32_t shadows = word();
            for (uint32_t i = 0; i < shadows; ++i) {
                geom::LightShadowRecord r;
                const float width = number(), height = number(), from = number(), to = number();
                Mat4 place;
                read(place);
                rendmath::frustumSetOrtho(r.frustum, width, height, from, to, place);
                records.push_back(r);
            }
            dx9rend::shown[0] = dx9rend::shown[1] = 0;
            t->updateWaterConstants();
            const auto start = std::chrono::steady_clock::now();
            for (int r = 0; r < repeat; ++r) {
                cells.clear();
                t->drawWaterGrid(sea);
            }
            spent += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count();
            ++asked;
            for (int at : { 412, 392, 396, 400, 404, 444, 452, 456, 460 }) tell(constant(at));
            tell(dx9rend::shown[0]);
            tell(dx9rend::shown[1]);
            tell(terrainarith::waterAlpha(cameraPlace.m[13], sea, t->m_waterAlphaHeightMul, t->m_waterAlphaAdd));
            tell(static_cast<uint32_t>(cells.size()));
            for (const Cell& c : cells) { tell(c.shader); tell(c.lit); for (float f : c.world) tell(f); }
        }
    }
    return finish(argv[2], spent, asked, repeat);
}
