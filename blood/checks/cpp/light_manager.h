// What the checks of the light manager share: the engine's XpLightManager.cpp taken in whole, one block of memory
// for its records, stand-in objects, and the words of the script and the answers. Included once, by the check.
#include <windows.h>
inline int InflateRect(RECT* r, int x, int y) { r->left -= x; r->top -= y; r->right += x; r->bottom += y; return 1; }
#include "Geom/XpLightManager.cpp"
#include "Game/Objects/Visual/LightSource.h"
#include "Game/Objects/Visual/LightSourceTemplate.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

using namespace dice::hfe;

// The engine's own managers, which this program has none of until the check gives it one.
namespace dice { namespace hfe {
decltype(objectManager) objectManager = nullptr;
decltype(playerManager) playerManager = nullptr;
decltype(classManager) classManager = nullptr;
namespace world {
class PhysicsNodeManager;
class ResponsePhysicsManager;
ObjectManager* objectManager = nullptr;
PhysicsNodeManager* physicsNodeManager = nullptr;
ResponsePhysicsManager* responsePhysicsManager = nullptr;
}
namespace geom {
decltype(g_LightManager) g_LightManager = nullptr;
decltype(g_DebugRenderer) g_DebugRenderer = nullptr;
decltype(g_HemiMapManager) g_HemiMapManager = nullptr;
decltype(g_StaticMeshRenderer) g_StaticMeshRenderer = nullptr;
decltype(g_Terrain) g_Terrain = nullptr;
}
namespace dx9rend {
void* g_rendererBase = nullptr;
void* g_shaderManager = nullptr;
void* g_OverGrowth = nullptr;
}
}}

// The engine keeps its light sets by address and the Blood port by number, so the lights and the manager's own
// records come from one block, each behind the last.
static void* take(size_t size) {
    // Made at the first call, because the engine's own start-up code already asks for memory.
    static const size_t whole = 64u << 20;
    static unsigned char* const block = static_cast<unsigned char*>(std::calloc(1, whole));
    static size_t used = 0;
    void* const p = block + used;
    used += (size + 63) & ~size_t(63);
    if (used > whole) { std::fprintf(stderr, "the check's block of memory is full\n"); std::exit(2); }
    return p;
}
namespace renddx9abi {
void* engineAlloc(unsigned int size) { return take(size); }
void engineFree(void*) {}
void logf(const char*, ...) {}
unsigned int addr(const void*) { return 0; }
}

static void notHere() { std::fprintf(stderr, "the engine asked for something this check does not have\n"); std::_Exit(3); }

// An object whose virtual functions are all notHere, except those given with `answer`.
struct Fake {
    void* slots[256];
    void** table = slots;
    Fake() { for (void*& s : slots) s = reinterpret_cast<void*>(&notHere); }
    template <class Method> void answer(Method method, void* with) {
        ptrdiff_t raw[2];
        static_assert(sizeof(method) == sizeof(raw), "a pointer to a virtual function is two words");
        std::memcpy(raw, &method, sizeof(raw));
        if (!(raw[0] & 1) || raw[1]) { std::fprintf(stderr, "not a plain virtual function\n"); std::exit(2); }
        slots[(raw[0] - 1) / sizeof(void*)] = with;
    }
    void* object() { return &table; }
};

// Every function of it does nothing. It stands for the graphics device, whose textures hold nothing, and for the lists
// other parts of the engine keep of each object, none of which a light list depends on.
static long quiet() { return 0; }
struct FakeDevice : Fake { FakeDevice() { for (void*& s : slots) s = reinterpret_cast<void*>(&quiet); } };
static void* deviceObject() { static FakeDevice device; return device.object(); }
namespace dice { namespace hfe { namespace dx9rend {
void* textureManagerCreateEmpty(unsigned int, unsigned int, unsigned int, unsigned int, unsigned int, void*) { return take(256); }
void* textureManagerCreateCube(unsigned int, unsigned int, unsigned int, unsigned int, void*) { return take(256); }
TextureLockRecord* textureLock(EngineTexture*, unsigned int, unsigned int) {
    static unsigned char texels[256 * 256 * 4];
    static TextureLockRecord lock = {};
    lock.bpp = 32;
    lock.pBits = texels;
    return &lock;
}
bool textureUnlock(EngineTexture*, TextureLockRecord*) { return true; }
IDirect3DSurface9* textureGetLevelSurface(EngineTexture*, unsigned int, unsigned int) { return static_cast<IDirect3DSurface9*>(deviceObject()); }
static int bestQuality(void*, int) { return 3; }
IVideoOptions* rendererGetVideoOptions() {
    static Fake options;
    options.answer(&IVideoOptions::getQuality, reinterpret_cast<void*>(&bestQuality));
    return static_cast<IVideoOptions*>(options.object());
}
bool deviceCapsIsNvidia() { return true; }
void registerDeviceLostResetListener(DeviceLostResetListener*, int) {}
void registerRenderPathListener(RenderPathListener*) {}
}}}
HRESULT WINAPI D3DXLoadSurfaceFromSurface(IDirect3DSurface9*, const PALETTEENTRY*, const RECT*, IDirect3DSurface9*, const PALETTEENTRY*, const RECT*, DWORD, D3DCOLOR) { return 0; }

static std::vector<uint32_t> script, answers;
static size_t wordAt = 0;
static uint32_t word() { if (wordAt >= script.size()) { std::fprintf(stderr, "the script is cut short\n"); std::exit(2); } return script[wordAt++]; }
static float number() { const uint32_t w = word(); float f; std::memcpy(&f, &w, 4); return f; }
static void tell(uint32_t w) { answers.push_back(w); }
static void tell(float f) { uint32_t w; std::memcpy(&w, &f, 4); answers.push_back(w); }
static void tell(const Vec3& v) { tell(v.x); tell(v.y); tell(v.z); }
static void tell(const Frustum& f) {
    for (int i = 0; i < 6; ++i) { tell(f.m_planes[i].normal); tell(f.m_planes[i].d); }
    for (int i = 0; i < 8; ++i) tell(f.m_corners[i]);
}
static void read(Vec3& v) { v.x = number(); v.y = number(); v.z = number(); }
static void read(Mat4& m) { for (float& f : m.m) f = number(); }

// Reads the script named in argv and returns how often each timed call is repeated.
static int begin(int argc, char** argv) {
    if (argc != 4) { std::fprintf(stderr, "usage: %s SCRIPT OUT REPEAT\n", argv[0]); std::exit(2); }
    std::ifstream in(argv[1], std::ios::binary);
    const std::vector<char> raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    script.resize(raw.size() / 4);
    std::memcpy(script.data(), raw.data(), script.size() * 4);
    return std::atoi(argv[3]);
}
static int finish(const char* path, long long spent, unsigned long long asked, int repeat) {
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(answers.data()), answers.size() * 4);
    std::printf("%zu %.3f\n", answers.size(), asked && repeat ? double(spent) / double(asked) / repeat : 0.0);
    return 0;
}

// The light manager of a level, as the engine builds it, and the renderer it asks.
static geom::LightManager* newManager() {
    geom::LightManager* const manager = static_cast<geom::LightManager*>(take(sizeof(geom::LightManagerData)));
    static dx9rend::RendDX9Base renderer;
    renderer.device = static_cast<IDirect3DDevice9*>(deviceObject());
    dx9rend::g_rendererBase = &renderer;
    geom::constructLightManager(manager);
    geom::g_LightManager = manager;
    return manager;
}
