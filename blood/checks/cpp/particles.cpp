// Runs the C++ client's own particle classes through a script of effect settings and ticks, and prints every
// particle after each tick as the bits of its numbers. Stand-ins: a camera and a frame counter that never hide an
// effect, no water, a light manager that knows one
// number, and no graphics card. The wind is the engine's own WindManager.
#include "Core/ConsoleObjectMacro.h"
// Without the console: its objects register themselves before main.
#undef BF2_CONSOLE_OBJECT
#undef BF2_CONSOLE_PROPERTY
#undef BF2_CONSOLE_FIELD
#undef BF2_CONSOLE_PROPERTY_FN
#undef BF2_CONSOLE_METHOD_0_STATIC_ACTIVE
#undef BF2_CONSOLE_METHOD_0_RET_ACTIVE
#define BF2_CONSOLE_OBJECT(...)
#define BF2_CONSOLE_PROPERTY(...)
#define BF2_CONSOLE_FIELD(...)
#define BF2_CONSOLE_PROPERTY_FN(...)
#define BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(...)
#define BF2_CONSOLE_METHOD_0_RET_ACTIVE(...)
#include "Geom/ParticleSystem/ParticleSystemManager.cpp"
#include <chrono>
#include <iostream>
#include <sstream>

namespace {
unsigned int g_frame = 1;
float g_near = 0.1f;
dice::hfe::Mat4 g_camera;
void* nothing(...) { return 0; }
unsigned int frameOrdinal(void*) { return g_frame; }
dice::hfe::Mat4* viewMatrix(void*) { return &g_camera; }
float nearPlane(void*) { return g_near; }
float farPlane(void*) { return 1.0e6f; }
// The Itanium ABI keeps a virtual method's table offset, plus one, in the first word of its member pointer.
template<class M> size_t slot(M method) { size_t words[2]; std::memcpy(words, &method, sizeof words); return (words[0] - 1) / sizeof(void*); }
void* viewTable[256]; void* viewObject[4] = { viewTable };
void* lightTable[256]; void* lightObject[4] = { lightTable };
float effectLight(void*) { return 1.0f; }
void* rendererTable[256]; void* rendererObject[4] = { rendererTable };
float g_constants[1024];
}
namespace renddx9abi {
void* engineAlloc(unsigned int size) { return std::calloc(1, size + 16); }
void engineFree(void* p) { std::free(p); }
unsigned addr(const void*) { return 0; }
void logf(const char*, ...) {}
Debug::~Debug() {}
}
namespace dice { namespace hfe {
namespace geom { LightManager* g_LightManager = reinterpret_cast<LightManager*>(lightObject); IBase* g_ParticleSystemManager = 0; }
namespace dx9rend {
void* g_rendererBase = rendererObject;
unsigned int rendererFrameOrdinal() { return g_frame; }
unsigned char* raShaderConstantsAt(unsigned int offset) { return reinterpret_cast<unsigned char*>(g_constants) + offset; }
IRenderView* rendererGetRenderViewDup() { return reinterpret_cast<IRenderView*>(viewObject); }
int bufferManagerSwapPool(int) { return 0; }
void* bufferManagerCreateIndexBuffer(unsigned int, unsigned int, unsigned int) { return 0; }
}
namespace geom {

const Vec3* terrainOriginScratch(const Vec3& in) { static Vec3 copy; copy = in; return &copy; }
const float* staticMeshPackVec4(const float v[3], float w) { static float out[4]; std::memcpy(out, v, 12); out[3] = w; return out; }

static unsigned int bits(float f) { unsigned int u; std::memcpy(&u, &f, 4); return u; }
static float number(const std::string& s) { return static_cast<float>(std::atof(s.c_str())); }
static bool truth(const std::string& s) { return number(s) != 0.0f; }
static std::vector<float> parts(const std::string& s)
{
    std::vector<float> out; std::istringstream in(s); std::string word;
    while (std::getline(in, word, '/')) out.push_back(number(word));
    out.resize(4); return out;
}
static Vec3 vec3(const std::string& s) { std::vector<float> p = parts(s); return Vec3{ p[0], p[1], p[2] }; }
static Vec4 vec4(const std::string& s) { std::vector<float> p = parts(s); Vec4 v; std::memcpy(&v, p.data(), 16); return v; }
static RandomDistribution lot(const std::string& s)
{
    std::vector<float> p = parts(s); RandomDistribution d;
    std::memset(&d, 0, sizeof d);
    const std::string name = s.substr(0, s.find('/'));
    d.distribution = name == "CRD_UNIFORM" ? CRD_UNIFORM : name == "CRD_EXPONENTIAL" ? CRD_EXPONENTIAL
        : name == "CRD_NORMAL" ? CRD_NORMAL : CRD_NONE;
    d.value = p[1]; d.variation = p[2]; d.relative = p[3] != 0;
    return d;
}
static int among(const std::string& s, const char* const* names, int count, int other)
{ for (int i = 0; i < count; ++i) if (!strcasecmp(s.c_str(), names[i])) return i; return other; }

// One script line, through the setters that Game/Objects/Fx/ParticleSystemTemplates.cpp calls for it.
static void take(IParticleSystemTemplate* t, int type, const std::string& c, const std::string& v)
{
    static const char* const shapes[] = { "Standard", "RadialDirection", "Radial", "Box" };
    static const char* const levels[] = { "Low", "Medium", "High" };
    static const char* const kinds[] = { "Sorted", "PointSprite", "Additive" };
    static const char* const orders[] = { "Front", "Back", "Low" };
    static const char* const blends[] = { "AlphaBlend", "Additive" };
    static int shape = 0;
    IParticleSpriteSystemTemplate* const s = static_cast<IParticleSpriteSystemTemplate*>(t);
    IParticleSystemTemplateType0* const t0 = type == 0 ? static_cast<IParticleSystemTemplateType0*>(t) : 0;
    IParticleSystemTemplateType1* const t1 = type == 1 ? static_cast<IParticleSystemTemplateType1*>(t) : 0;
    IParticleSystemTemplateType2* const t2 = type == 2 ? static_cast<IParticleSystemTemplateType2*>(t) : 0;
    IParticleSystemTemplateType4* const t4 = type == 4 ? static_cast<IParticleSystemTemplateType4*>(t) : 0;
#define ALL(name, call, value) if (c == name) { t->call(value); return; }
#define SPRITE(name, call, value) if (c == name) { s->call(value); return; }
#define SOME(name, call, value) if (c == name) { if (t0) t0->call(value); if (t4) t4->call(value); return; }
#define MOST(name, call, value) if (c == name) { if (t0) t0->call(value); if (t4) t4->call(value); if (t2) t2->call(value); return; }
    if (c == "emittertype") { shape = among(v, shapes, 4, shape); t->setEmitterType(shape); return; }
    if (c == "loddistance") { const int n = among(v, levels, 3, -1); if (n >= 0) t->setLodDistance(n); return; }
    if (c == "emitprio") { const int n = among(v, levels, 3, -1); if (n >= 0) t->setEmitPrio(n); return; }
    if (c == "particletype") { if (t0) t0->setParticleType(among(v, kinds, 3, 0)); return; }
    if (c == "blendmode") { if (t1) t1->setBlendMode(among(v, blends, 2, 0)); return; }
    if (c == "draworder") { if (t1) t1->setDrawOrder(among(v, orders, 3, 0)); if (t0) t0->setDrawOrder(among(v, orders, 2, 0)); return; }
    ALL("emitradius", setEmitRadius, vec3(v)) ALL("islocalsystem", setIsLocalSystem, truth(v))
    ALL("radialdirection", setRadialDirection, number(v)) ALL("randomradialdirection", setRandomRadialDirection, number(v))
    ALL("emitrangex", setEmitRangeX, lot(v)) ALL("emitrangey", setEmitRangeY, lot(v)) ALL("emitrangez", setEmitRangeZ, lot(v))
    ALL("emitfrequency", setEmitFrequency, number(v)) ALL("emitspeed", setEmitSpeed, number(v))
    ALL("prewarmtime", setPreWarmTime, number(v)) ALL("emittime", setEmitTime, number(v)) ALL("islooping", setIsLooping, truth(v))
    ALL("emitdelay", setEmitDelay, number(v)) ALL("randomdirectionangle", setRandomDirectionAngle, vec3(v))
    ALL("emitdirection", setEmitDirection, vec3(v)) ALL("rotationgraph", setRotationGraph, vec4(v))
    ALL("randomtimetolive", setRandomTimeToLive, number(v)) ALL("timetolive", setTimeToLive, number(v))
    ALL("gravity", setGravity, number(v)) ALL("airresistance", setAirResistance, number(v)) ALL("randomspeed", setRandomSpeed, number(v))
    ALL("gravitygraph", setGravityGraph, vec4(v)) ALL("airresistancegraph", setAirResistanceGraph, vec4(v))
    ALL("emitspeedgraph", setEmitSpeedGraph, vec4(v)) ALL("transparencygraph", setTransparencyGraph, vec4(v))
    ALL("windaffectionfactor", setWindAffectionFactor, number(v)) ALL("collisionenable", setCollisionEnable, truth(v))
    ALL("collisionspeedalongnormal", setCollisionSpeedAlongNormal, number(v))
    ALL("collisionspeedalongplane", setCollisionSpeedAlongPlane, number(v))
    SPRITE("particlemaxsize", setParticleMaxSize, number(v)) SPRITE("randomsize", setRandomSize, number(v))
    SPRITE("randomintensity", setRandomIntensity, number(v)) SPRITE("sizegraph", setSizeGraph, vec4(v))
    SPRITE("alphacull", setAlphaCull, number(v)) SPRITE("directionalscale", setDirectionalScale, number(v))
    SPRITE("isstaticsystem", setIsStaticSystem, truth(v)) SPRITE("color1", setColor1, vec3(v)) SPRITE("color2", setColor2, vec3(v))
    SPRITE("colorblendgraph", setColorBlendGraph, vec4(v))
    if (c == "randomrotation") { if (t1) t1->setRandomRotation(vec3(v)); }
    if (c == "randomrotationspeed") { if (t1) t1->setRandomRotationSpeed(vec3(v)); }
    if (c == "rotationspeed") { if (t1) t1->setRotationSpeed(vec3(v)); }
    SOME("randomrotation", setRandomRotation, number(v)) SOME("randomrotationspeed", setRandomRotationSpeed, number(v))
    SOME("rotationspeed", setRotationSpeed, number(v)) SOME("animationplayonce", setAnimationPlayOnce, truth(v))
    SOME("animationrandomizedstartframe", setAnimationRandomizedStartFrame, truth(v))
    MOST("animationenable", setAnimationEnable, truth(v)) MOST("animationspeed", setAnimationSpeed, number(v))
    MOST("animationframecount", setAnimationFrameCount, static_cast<unsigned int>(std::atoi(v.c_str())))
    MOST("animationframecountx", setAnimationFrameCountX, static_cast<unsigned int>(std::atoi(v.c_str())))
    if (c == "alignrotationtospeed") { if (type != 2) t->setAlignRotationToSpeed(truth(v)); return; }
    if (c == "nearcullingenable") { if (t0) t0->setNearCullingEnable(truth(v)); return; }
    if (c == "windagingfactor") { if (t0) t0->setWindAgingFactor(number(v)); return; }
    if (t2 && c == "numplanes") { t2->setNumPlanes(static_cast<unsigned int>(std::atoi(v.c_str()))); return; }
    if (t2 && c == "mintrailvelocity") { t2->setMinTrailVelocity(number(v)); return; }
}

struct Run { int type; IParticleSystemInstance* instance; IParticleSystemTemplate* shape; };

static void words(const float* p, std::initializer_list<int> which)
{ for (int i : which) std::printf(" %08x", bits(p[i])); }

static float curve(const Vec4& g, float t) { return ((g.x * t + g.y) * t + g.z) * t + g.w; }

// The renderer hands these settings to the game's shaders as they are, and the shaders work the rest out like this.
static void look(const Run& r, float share, float luck)
{
    const IParticleSpriteSystemTemplate* const t = static_cast<const IParticleSpriteSystemTemplate*>(r.shape);
    if (r.type != 1)
    {
        const float size = std::min(curve(t->getSizeGraph(), share), 1.0f) * t->getParticleMaxSize() + luck;
        const float alpha = std::min(std::max(curve(t->getTransparencyGraph(), share), 0.0f), 1.0f);
        std::printf(" %08x %08x", bits(size), bits(alpha));
    }
    const float blend = std::min(curve(t->getColorBlendGraph(), share), 1.0f);
    const Vec3 a = t->getColor1(), b = t->getColor2();
    std::printf(" %08x %08x %08x", bits(a.x + (b.x - a.x) * blend), bits(a.y + (b.y - a.y) * blend), bits(a.z + (b.z - a.z) * blend));
}

static void show(const Run& r, ParticleSystemManager* m, float dt)
{
    unsigned char* const self = reinterpret_cast<unsigned char*>(r.instance);
    void* const descriptor = r.type == 0 || r.type == 4 ? psmInstanceA<void*>(self, 0x2C) : psmInstanceB<void*>(self, 0x2C);
    unsigned char* const d = static_cast<unsigned char*>(descriptor);
    dx9rend::IRenderView* const view = dx9rend::rendererGetRenderViewDup();
    if (r.type == 2)
    {
        const unsigned int count = psmInstanceB<unsigned int>(self, 0x28), mask = psmInstanceB<unsigned int>(self, 0x17C);
        std::printf("n %u %08x\n", count, bits(psmInstanceB<float>(self, 0x190)));
        for (unsigned int k = 0; k < count; ++k)
        {
            const float* p = psmInstanceB<float**>(self, 0x14)[(psmInstanceB<unsigned int>(self, 0x178) + k) & mask];
            words(p, { 1, 2, 3, 4, 5, 6, 35, 36, 37, 38, 39, 40, 30, 29, 32, 34, 25, 26, 27 });
            for (unsigned int i = 0; i < 6 * psmDescriptor2<unsigned int>(descriptor, 0x220); ++i) std::printf(" %08x", bits(p[7 + i]));
            look(r, p[30], 0.0f);
            std::printf("\n");
        }
        return;
    }
    const unsigned int count = r.type == 1 ? psmInstanceB<unsigned int>(self, 0x28) : psmInstanceA<unsigned int>(self, 0x28);
    float** const list = r.type == 1 ? psmInstanceB<float**>(self, 0x14) : psmInstanceA<float**>(self, 0x24);
    std::printf("n %u\n", count);
    for (unsigned int i = 0; i < count; ++i)
    {
        float* const p = list[i];
        unsigned char* const raw = reinterpret_cast<unsigned char*>(p);
        if (r.type == 0)
        {
            psmSpriteField<float>(m->m_particleSystemRenderer, 0x1C3C) = dt;
            psmUpdateParticleDrawState(m->m_particleSystemRenderer, raw, d, self);
            words(p, { 18, 19, 20, 6, 7, 8, 24, 25, 26, 27, 28, 29, 9, 10, 4, 32, 31, 30, 12, 22 });
            look(r, p[9], p[10]);
        }
        else if (r.type == 4)
        {
            psmNsaField<float>(m->m_nsaParticleSystemRenderer, 0x42C) = dt;
            psmUpdateNsaDrawState(m->m_nsaParticleSystemRenderer, raw, d, self, view);
            words(p, { 1, 2, 3, 4, 5, 6, 23, 24, 25, 26, 27, 28, 29, 30, 31, 9, 12, 19, 34, 33, 32,
                       38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49 });
            look(r, p[9], p[12]);
        }
        else
        {
            psmMeshField<float>(m->m_meshParticlesRenderer, 0x1C20) = dt;
            psmDrawField<float>(raw, 0x6C) = psmDrawField<float>(raw, 0x70);
            psmUpdateMeshParticleDrawState(m->m_meshParticlesRenderer, raw, d, self, view);
            for (int at : { 0x44, 0x48, 0x4C, 0x50, 0x54, 0x58, 0x84, 0x88, 0x8C, 0x90, 0x94, 0x98, 0x5C, 0x68, 0x78,
                            0xA8, 0xAC, 0xB0, 0x9C, 0xA0, 0xA4, 0x6C })
                std::printf(" %08x", bits(psmDrawField<float>(raw, at)));
            const float* const matrix = psmDrawField<Mat4>(raw, 4).m;
            for (int k : { 0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14 }) std::printf(" %08x", bits(matrix[k]));
            look(r, psmDrawField<float>(raw, 0x5C), 0.0f);
        }
        std::printf("\n");
    }
}

} } }

int main()
{
    using namespace dice::hfe;
    using namespace dice::hfe::geom;
    for (void*& t : viewTable) t = reinterpret_cast<void*>(&nothing);
    for (void*& t : lightTable) t = reinterpret_cast<void*>(&nothing);
    lightTable[slot(&LightManager::getDefaultEffectLightAffectionFactor)] = reinterpret_cast<void*>(&effectLight);
    for (void*& t : rendererTable) t = reinterpret_cast<void*>(&nothing);
    viewTable[slot(&dx9rend::IRenderView::getViewMatrixPtr)] = reinterpret_cast<void*>(&viewMatrix);
    viewTable[slot(&dx9rend::IRenderView::getNearPlane)] = reinterpret_cast<void*>(&nearPlane);
    viewTable[slot(&dx9rend::IRenderView::getFarPlane)] = reinterpret_cast<void*>(&farPlane);
    rendererTable[slot(&dx9rend::IRenderer::getFrameOrdinal)] = reinterpret_cast<void*>(&frameOrdinal);
    g_camera = Mat4::getIdentity();
    g_constants[0x1BC / 4] = -1.0e6f;

    ParticleSystemManager* const m = static_cast<ParticleSystemManager*>(std::calloc(1, sizeof(ParticleSystemManager)));
    new (&m->m_pendingReclassification) std::set<IParticleSystemInstance*>();
    g_ParticleSystemManager = reinterpret_cast<IBase*>(m);
    m->m_poolsInitialized = 1; m->m_qualityLevel = 2; m->m_shaderQuality = 3; m->m_value8C08 = 0.75f;
    m->m_effectiveViewDistance = 1.0e6f;
    const float tiers[3] = { 0.4f, 0.55f, 0.7f };
    std::memcpy(m->m_tierThresholds, tiers, sizeof tiers);
    int* const counts[5] = { &m->m_type0PoolCount, &m->m_type1PoolCount, &m->m_type2PoolCount, &m->m_type3PoolCount, &m->m_type4PoolCount };
    const int sizes[5] = { 1000, 700, 600, 400, 1000 };
    for (int k = 0; k < 5; ++k) *counts[k] = sizes[k];
    psmAllocatePool(m->m_type0PoolBacking, m->m_type0FreeList, m->m_type0PoolCount, 148, 0);
    psmAllocatePool(m->m_type1PoolBacking, m->m_type1FreeList, m->m_type1PoolCount, 192, 1);
    psmAllocatePool(m->m_type2PoolBacking, m->m_type2FreeList, m->m_type2PoolCount, 168, 2);
    psmAllocatePool(m->m_type4PoolBacking, m->m_type4FreeList, m->m_type4PoolCount, 200, 4);
    for (unsigned int sides = 1; sides <= 3; ++sides) psmCreateTrailSide(m->m_trailRenderer, sides);
    world::WindManager wind;
    m->m_windManager = reinterpret_cast<IBase*>(&wind); m->m_windEnabled = 1;

    Mat4 parent = Mat4::getIdentity();
    std::vector<Run> runs;
    IParticleSystemTemplate* shape = 0;
    int type = 0, serial = 0;
    long long spent = 0, ticks = 0;
    std::string line;
    while (std::getline(std::cin, line))
    {
        std::istringstream in(line);
        std::string op, value; in >> op;
        std::getline(in >> std::ws, value);
        std::istringstream rest(value);
        if (op == "new")
        {
            for (Run& r : runs) r.instance->reserved02();
            runs.clear(); parent = Mat4::getIdentity();
            for (ParticleSystemInstanceVector& bucket : m->m_renderBuckets) bucket.clear();
            m->m_pendingClassification.clear(); m->m_instances.clear();
            psmType0Random = { 0x759DC150u, false, 0 };
            wind.setGlobalWindSpeed(0);
        }
        else if (op == "effect")
        {
            rest >> type;
            const ParticleSystemName name(("effect" + std::to_string(serial++)).c_str());
            shape = psm_createParticleSystem(m, type, &name);
            if (type != 4) { shape->setEmitterType(0); shape->refreshDerivedState(); }
            if (type == 2) { shape->setEmitRadius(Vec3{ 1, 1, 0 }); shape->refreshDerivedState(); }
        }
        else if (op == "wind") { Vec3 d; float speed; rest >> speed >> d.x >> d.y >> d.z; wind.setGlobalWindDirection(d); wind.setGlobalWindSpeed(speed); }
        else if (op == "place") { for (float& x : parent.m) { std::string w; rest >> w; x = number(w); } }
        else if (op == "camera") { for (float& x : psmSpriteField<Mat4>(m->m_particleSystemRenderer, 0x1C98).m) { std::string w; rest >> w; x = number(w); } }
        else if (op == "start")
        {
            shape->refreshDerivedState();
            IParticleSystemInstance* const made = psm_createInstance(m, shape);
            made->reserved13(reinterpret_cast<intptr_t>(&parent));
            made->reserved03(false);
            runs.push_back(Run{ type, made, shape });
        }
        else if (op == "stop") runs.back().instance->reserved04();
        else if (op == "moving") { Vec3 d; float speed; rest >> speed >> d.x >> d.y >> d.z; runs.back().instance->reserved16(d); runs.back().instance->reserved19(speed); }
        else if (op == "ground") { float plane[4]; rest >> plane[0] >> plane[1] >> plane[2] >> plane[3]; runs.back().instance->reserved18(plane); }
        else if (op == "tick")
        {
            const float dt = number(value);
            const auto before = std::chrono::steady_clock::now();
            for (Run& r : runs) r.instance->reserved41(dt);
            spent += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - before).count();
            ++ticks;
            for (Run& r : runs) show(r, m, dt);
        }
        else if (!op.empty() && shape) { take(shape, type, op, value); shape->refreshDerivedState(); }
    }
    std::fprintf(stderr, "%lld %lld\n", spent, ticks);
}
