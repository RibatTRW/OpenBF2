// Minimal host seams for the real ModeMisc C++ sources in the D11 parity oracle.
#include "stubs.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "Core/IBase.h"
#include "Core/EventManager.h"
#include "Core/SettingsRepostitory.h"
#include "RendDX9/Texture.h"
#include "RendDX9/TextureAtlas/TextureAtlas.h"
#include "RendDX9/ShaderParameter.h"
#include "RendDX9/QueueProfiler.h"
#include "RendDX9/RendDX9Base.h"
#include "RendMisc/IRenderView.h"
#include "RendDX9Abi/BfMemory.h"
#include "RendDX9Abi/Frontier.h"
#include "GeomMisc/Debug.h"
#include "GeomMisc/FontSystem/HiDpiFontTexture.h"

namespace dice { namespace hfe {
EventManager* eventManager = nullptr;
SettingsRepostitory* settings = nullptr;
namespace geom {
IBase* g_QuadDrawer = nullptr;
void quadDrawerSubmit(void*, void*, void*, float, float, float, float);
}
namespace dx9rend {
void* g_shaderManager = reinterpret_cast<void*>(1);
static unsigned char g_rendererBaseStorage[0x800] = {};
void* g_rendererBase = g_rendererBaseStorage;
}
}}

using namespace dice::hfe;
using namespace dice::hfe::dx9rend;

// ---------- events and parameter stubs ----------
std::vector<StubEvent> g_events;
static std::map<std::string, int> g_paramIds;
static std::map<std::string, int> g_valueCounts;

static void initParamTables() {
    if (!g_paramIds.empty()) return;
    const char* names[] = {
        "matWORLD","matVIEW","matPROJ","ALPHABLEND","SRCBLEND","DESTBLEND",
        "ALPHATEST","ALPHAFUNC","ALPHAREF","ZMODE","ZFUNC","ZWRITEENABLE",
        "TEXLAYER0","TEXLAYER1","STENCILREF","STENCILPASS","CONVERTPOSTO8BITMAT",
        "SCALEDOWN2X2SAMPLEOFFSETS","SCALEDOWN4X4SAMPLEOFFSETS","SCALEDOWN4X4LINEARSAMPLEOFFSETS",
        "GAUSSIANBLUR5X5CHEAPSAMPLEOFFSETS","GAUSSIANBLUR5X5CHEAPSAMPLEWEIGHTS",
        "GAUSSIANBLUR15X15HORIZONTALSAMPLEOFFSETS","GAUSSIANBLUR15X15HORIZONTALSAMPLEWEIGHTS",
        "GAUSSIANBLUR15X15VERTICALSAMPLEOFFSETS","GAUSSIANBLUR15X15VERTICALSAMPLEWEIGHTS",
        "GROWABLEPOISSON13SAMPLEOFFSETS","TEXELSIZE","GLOWHORIZOFFSETS","GLOWHORIZWEIGHTS",
        "GLOWVERTOFFSETS","GLOWVERTWEIGHTS","HIGHPASSGATE","BLOOMHORIZOFFSETS",
        "BLOOMVERTOFFSETS","BLURSTRENGTH","CUSTOMMTX","BLENDALPHA"
    };
    for (int i = 0; i < 38; ++i) g_paramIds[names[i]] = i;
    g_valueCounts["CONVERTPOSTO8BITMAT"] = 16;
    g_valueCounts["matWORLD"] = 16;
    g_valueCounts["matVIEW"] = 16;
    g_valueCounts["matPROJ"] = 16;
    g_valueCounts["SCALEDOWN2X2SAMPLEOFFSETS"] = 16;
    g_valueCounts["SCALEDOWN4X4SAMPLEOFFSETS"] = 64;
    g_valueCounts["SCALEDOWN4X4LINEARSAMPLEOFFSETS"] = 16;
    g_valueCounts["GAUSSIANBLUR5X5CHEAPSAMPLEOFFSETS"] = 52;
    g_valueCounts["GAUSSIANBLUR5X5CHEAPSAMPLEWEIGHTS"] = 13;
    g_valueCounts["GAUSSIANBLUR15X15HORIZONTALSAMPLEOFFSETS"] = 60;
    g_valueCounts["GAUSSIANBLUR15X15HORIZONTALSAMPLEWEIGHTS"] = 15;
    g_valueCounts["GAUSSIANBLUR15X15VERTICALSAMPLEOFFSETS"] = 60;
    g_valueCounts["GAUSSIANBLUR15X15VERTICALSAMPLEWEIGHTS"] = 15;
    g_valueCounts["GROWABLEPOISSON13SAMPLEOFFSETS"] = 48;
    g_valueCounts["GLOWHORIZOFFSETS"] = 5;
    g_valueCounts["GLOWHORIZWEIGHTS"] = 5;
    g_valueCounts["GLOWVERTOFFSETS"] = 5;
    g_valueCounts["GLOWVERTWEIGHTS"] = 5;
    g_valueCounts["BLOOMHORIZOFFSETS"] = 5;
    g_valueCounts["BLOOMVERTOFFSETS"] = 5;
    g_valueCounts["BLURSTRENGTH"] = 1;
    g_valueCounts["BLENDALPHA"] = 4;
    g_valueCounts["HIGHPASSGATE"] = 1;
}

static void pushEvent(const std::string& name, uint8_t kind, int32_t ival, const float* vals, uint32_t n) {
    initParamTables();
    StubEvent e;
    std::memset(&e, 0, sizeof e);
    auto it = g_paramIds.find(name);
    e.name = it == g_paramIds.end() ? 255 : static_cast<uint8_t>(it->second);
    e.kind = kind;
    e.ival = ival;
    e.n = n > 64 ? 64 : n;
    for (uint32_t i = 0; i < e.n; ++i) e.vals[i] = vals[i];
    g_events.push_back(e);
}
void stub_clear_events() { g_events.clear(); }

class StubOwner : public ParameterOwner {
public:
    explicit StubOwner(const std::string& n) : name(n), refs(1) {}
    int getRef() const override { return refs; }
    int addRef() override { return ++refs; }
    int release() override { int r = --refs; if (r == 0) delete this; return r; }
    void* getD3DXParam() const override { return nullptr; }
    void setD3DXParam(void*) override {}
    bool isParameterUsed() const override { return true; }
    void setValue(const void* data, unsigned int count) override {
        initParamTables();
        int id = g_paramIds[name];
        if (name == "TEXLAYER0" || name == "TEXLAYER1" || name == "CUSTOMMTX") {
            void* p = const_cast<void*>(data);
            int v = p ? stub_texture_id(p) : 0;
            if (p == stub_custom_matrix_ptr()) v = 777;
            StubEvent e; std::memset(&e, 0, sizeof e);
            e.name = static_cast<uint8_t>(id); e.kind = 4; e.ival = v; e.n = 0;
            g_events.push_back(e);
            return;
        }
        if (name == "BLURSTRENGTH") {
            float v = data ? *static_cast<const float*>(data) : 0.0f;
            StubEvent e; std::memset(&e, 0, sizeof e);
            e.name = static_cast<uint8_t>(id); e.kind = 0; e.n = 1; e.vals[0] = v;
            g_events.push_back(e);
            return;
        }
        uint32_t n = g_valueCounts.count(name) ? g_valueCounts[name] : 0;
        if (n == 0) {
            StubEvent e; std::memset(&e, 0, sizeof e);
            e.name = static_cast<uint8_t>(id); e.kind = 0; e.n = 0;
            g_events.push_back(e);
            return;
        }
        StubEvent e; std::memset(&e, 0, sizeof e);
        e.name = static_cast<uint8_t>(id); e.kind = 0; e.n = n;
        std::memcpy(e.vals, data, n * sizeof(float));
        g_events.push_back(e);
    }
    void setBool(unsigned char value) override {
        initParamTables();
        StubEvent e; std::memset(&e, 0, sizeof e);
        e.name = static_cast<uint8_t>(g_paramIds[name]); e.kind = 3; e.ival = value ? 1 : 0;
        g_events.push_back(e);
    }
    void setInt(int value) override {
        initParamTables();
        StubEvent e; std::memset(&e, 0, sizeof e);
        e.name = static_cast<uint8_t>(g_paramIds[name]); e.kind = 2; e.ival = value;
        g_events.push_back(e);
    }
    void setFloat(float value) override {
        initParamTables();
        StubEvent e; std::memset(&e, 0, sizeof e);
        e.name = static_cast<uint8_t>(g_paramIds[name]); e.kind = 1; e.n = 1; e.vals[0] = value;
        g_events.push_back(e);
    }
    void setMatrixPointerArray(const void* const*, unsigned int) override {}
    unsigned int getTypeCode() const override { return 0; }
    std::string name;
    int refs;
};

ShaderParameter::ShaderParameter(ParameterOwner* owner) : m_refCount(1), m_owner(owner) {
    if (m_owner) m_owner->addRef();
}
ShaderParameter::~ShaderParameter() { if (m_owner) m_owner->release(); }
int ShaderParameter::getRef() const { return m_refCount; }
int ShaderParameter::addRef() { return ++m_refCount; }
int ShaderParameter::release() { int r = --m_refCount; if (!r) delete this; return r; }
void* ShaderParameter::getD3DXParam() const { return m_owner->getD3DXParam(); }
void ShaderParameter::setD3DXParam(void* h) { m_owner->setD3DXParam(h); }
bool ShaderParameter::isParameterUsed() const { return true; }
void ShaderParameter::setValue(const void* d, unsigned int c) { m_owner->setValue(d, c); }
void ShaderParameter::setBool(unsigned char v) { m_owner->setBool(v); }
void ShaderParameter::setInt(int v) { m_owner->setInt(v); }
void ShaderParameter::setFloat(float v) { m_owner->setFloat(v); }
void ShaderParameter::setMatrixPointerArray(const void* const* m, unsigned int c) { m_owner->setMatrixPointerArray(m, c); }
unsigned int ShaderParameter::getTypeCode() const { return m_owner->getTypeCode(); }
void ShaderParameter::setOwner(ParameterOwner* o) { if (m_owner) m_owner->release(); m_owner = o; if (m_owner) m_owner->addRef(); }

static std::map<std::string, ShaderParameter*> g_params;
static ShaderParameter* getParam(const std::string& name) {
    auto it = g_params.find(name);
    if (it != g_params.end()) return it->second;
    ShaderParameter* p = new ShaderParameter(new StubOwner(name));
    g_params[name] = p;
    return p;
}

// ---------- texture and atlas stubs ----------
static std::map<std::string, EngineTexture*> g_namedTextures;
static std::map<EngineTexture*, int> g_texIds;
static std::map<EngineTexture*, std::vector<unsigned char>> g_texPixels;
static std::map<std::string, TextureAtlasEntry> g_atlasEntries;
static int g_nextTexId = 1;
static char g_atlasCacheDummy = 0;

static EngineTexture* makeTexture(const std::string& name, int w, int h) {
    EngineTexture* t = new EngineTexture();
    // Keep stub textures alive across releaseTexture: the real manager holds a cache reference,
    // and freeing a placement-new object with engineFree would corrupt the heap.
    t->refCount = 1000;
    t->width = static_cast<unsigned int>(w);
    t->height = static_cast<unsigned int>(h);
    t->resourceType = 3;
    t->face = 0x7FFFFFFF;
    t->name = name;
    int id = g_nextTexId++;
    g_texIds[t] = id;
    g_texPixels[t].assign(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u, 0);
    return t;
}
void stub_register_loaded(const std::string& name, int w, int h) {
    if (g_namedTextures.count(name)) return;
    g_namedTextures[name] = makeTexture(name, w, h);
}
int stub_texture_id(void* ptr) {
    if (!ptr) return 0;
    auto it = g_texIds.find(static_cast<EngineTexture*>(ptr));
    return it == g_texIds.end() ? 0 : it->second;
}
int stub_loaded_id(const std::string& name) {
    auto it = g_namedTextures.find(name);
    return it == g_namedTextures.end() ? 0 : stub_texture_id(it->second);
}
void* stub_custom_matrix_ptr() { return reinterpret_cast<void*>(0x5A5A00); }

int stub_register_atlas(const std::string& key, const std::string& page, int pw, int ph,
                        float uoff, float voff, float width, float height) {
    EngineTexture* p = nullptr;
    auto it = g_namedTextures.find(page);
    if (it == g_namedTextures.end()) {
        p = makeTexture(page, pw, ph);
        g_namedTextures[page] = p;
    } else {
        p = it->second;
    }
    TextureAtlasEntry e;
    e.width = width; e.height = height; e.uOffset = uoff; e.vOffset = voff; e.page = p;
    g_atlasEntries[key] = e;
    return stub_texture_id(p);
}

namespace dice { namespace hfe { namespace dx9rend {
void pathToLower(std::string& s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a'); }
void pathStripExtension(std::string& out, const std::string& in) {
    std::string work(in);
    for (char& c : work) if (c == '\\') c = '/';
    size_t dot = work.rfind('.');
    out = dot == std::string::npos ? work : work.substr(0, dot);
}
bool atlasCacheExists() { return false; }
void* atlasCacheEnsure() { return &g_atlasCacheDummy; }
void atlasCacheAddRef() {}
void atlasCacheClearPublished() {}
bool atlasCacheHasAtlases() { return true; }
bool atlasCacheLoadAtlases(const std::string&) { return true; }
TextureAtlasEntry* atlasCacheFind(const std::string& name) {
    auto it = g_atlasEntries.find(name);
    return it == g_atlasEntries.end() ? nullptr : &it->second;
}
void* textureManagerGetTexture(const std::string& name) {
    auto it = g_namedTextures.find(name);
    if (it != g_namedTextures.end()) return it->second;
    EngineTexture* t = makeTexture(name, 16, 16);
    g_namedTextures[name] = t;
    return t;
}
void* textureManagerCreateEmpty(unsigned int w, unsigned int h, unsigned int, unsigned int, unsigned int, void*) {
    EngineTexture* t = makeTexture("rt", static_cast<int>(w), static_cast<int>(h));
    g_texPixels[t].assign(static_cast<size_t>(w) * h * 4u, 0);
    g_namedTextures["rt#" + std::to_string(stub_texture_id(t))] = t;
    return t;
}
int textureManagerSwapDefaultMipClass(int) { return 0; }
int textureManagerSwapManaged(int) { return 0; }
int textureManagerSwapRecreateMode(int) { return 0; }
void textureManagerEvictFromCache(void*) {}
void textureAddRef(EngineTexture* t) { if (t) ++t->refCount; }
void textureReleaseRef(EngineTexture*& t) { if (t) { --t->refCount; t = nullptr; } }
int textureReleaseD3DResource(EngineTexture*) { return 0; }
void textureDtor(EngineTexture*) {}
TextureLockRecord* textureLock(EngineTexture* tex, unsigned int mip, unsigned int face) {
    TextureLockRecord* r = new TextureLockRecord();
    r->width = tex->width; r->height = tex->height; r->depth = 1; r->bpp = 32;
    r->mip = mip; r->face = face; r->staging = nullptr;
    auto& pix = g_texPixels[tex];
    r->pBits = pix.empty() ? nullptr : pix.data();
    return r;
}
bool textureUnlock(EngineTexture*, TextureLockRecord* r) { delete r; return true; }
IDirect3DSurface9* textureGetLevelSurface(EngineTexture*, unsigned int, unsigned int) { return nullptr; }
int readIntSetting(const char*, int d) { return d; }
}}}

// ---------- buffer stubs ----------
struct StubVB { std::string name; size_t stride; std::vector<unsigned char> data; };
struct StubIB { std::string name; std::vector<unsigned short> data; };
static std::map<void*, StubVB*> g_vbs;
static std::map<void*, StubIB*> g_ibs;
static void* g_boundVB = nullptr;
static void* g_boundIB = nullptr;
static unsigned int g_lastPassIndex = 0;
std::vector<StubQdBatch> g_qd_batches;
std::vector<StubFsDraw> g_fs_draws;
static std::vector<unsigned char> g_qdCapture; // staging from last QD lock
static unsigned int g_qdCaptureCount = 0;

void stub_clear_batches() { g_qd_batches.clear(); g_fs_draws.clear(); }

namespace dice { namespace hfe { namespace dx9rend {
int bufferManagerSwapPool(int) { return 0; }
void* bufferManagerCreateVertexBuffer(unsigned int count, unsigned int stride, unsigned int, const char* name) {
    StubVB* b = new StubVB(); b->name = name ? name : ""; b->stride = stride;
    b->data.assign(static_cast<size_t>(count) * stride, 0);
    g_vbs[b] = b;
    return b;
}
void* bufferManagerCreateIndexBuffer(unsigned int count, unsigned int, unsigned int) {
    StubIB* b = new StubIB(); b->name = "";
    b->data.assign(count, 0);
    g_ibs[b] = b;
    return b;
}
void* vertexBufferLock(void* wrapper, unsigned int offsetVerts, unsigned int countVerts, unsigned int) {
    auto it = g_vbs.find(wrapper);
    if (it == g_vbs.end()) return nullptr;
    StubVB* b = it->second;
    size_t off = static_cast<size_t>(offsetVerts) * b->stride;
    if (off > b->data.size()) off = 0;
    void* p = b->data.data() + off;
    if (b->name == "QuadDrawer") {
        unsigned int n = countVerts ? countVerts : (static_cast<unsigned int>((b->data.size() - off) / b->stride));
        g_qdCaptureCount = n;
    }
    return p;
}
bool vertexBufferUnlock(void*) { return true; }
void vertexBufferBindStream(void* wrapper, unsigned int) { g_boundVB = wrapper; }
void vertexBufferRelease(void*) {}
void* indexBufferLock(void* wrapper, unsigned int offsetIndices, unsigned int countIndices, unsigned int) {
    auto it = g_ibs.find(wrapper);
    if (it == g_ibs.end()) return nullptr;
    StubIB* b = it->second;
    return b->data.data() + offsetIndices;
}
bool indexBufferUnlock(void*) { return true; }
void indexBufferBind(void* wrapper) { g_boundIB = wrapper; }
void indexBufferRelease(void*) {}
void stateManagerPush() {}
void stateManagerPop() {}
IDirect3DSurface9* stateManagerGetRenderTarget(unsigned int) { return nullptr; }
void stateManagerSetRenderTarget(unsigned int, IDirect3DSurface9*) {}
void stateManagerSetDepthStencilSurface(IDirect3DSurface9*) {}
void stateManagerSetRenderState(unsigned int, unsigned int) {}
IDirect3DSurface9* rendererDepthStencilSurface() { return nullptr; }
bool rendererSetRenderTarget(unsigned int, IDirect3DSurface9*) { return true; }
void rendererDrawPrimitive(unsigned int primCount, unsigned int, unsigned int startVertex) {
    auto it = g_vbs.find(g_boundVB);
    if (it == g_vbs.end()) return;
    StubVB* b = it->second;
    if (b->name != "QuadDrawer") return;
    StubQdBatch batch;
    batch.base = startVertex;
    batch.count = primCount * 3;
    batch.pass = g_lastPassIndex;
    size_t off = static_cast<size_t>(startVertex) * b->stride;
    const float* f = reinterpret_cast<const float*>(b->data.data() + off);
    batch.verts.assign(f, f + static_cast<size_t>(batch.count) * 11u);
    g_qd_batches.push_back(batch);
}
void rendererDrawIndexedPrimitive(unsigned int primCount, unsigned int, int baseVertex,
                                  unsigned int, unsigned int numVertices, unsigned int startIndex) {
    auto itv = g_vbs.find(g_boundVB);
    auto iti = g_ibs.find(g_boundIB);
    if (itv == g_vbs.end() || iti == g_ibs.end()) return;
    StubVB* vb = itv->second;
    StubIB* ib = iti->second;
    if (vb->name != "FSQuadDrawer") return;
    StubFsDraw d;
    d.base = static_cast<uint32_t>(baseVertex);
    d.vertex_count = numVertices;
    d.start_index = startIndex;
    d.primitive_count = primCount;
    size_t voff = static_cast<size_t>(baseVertex) * vb->stride;
    const float* f = reinterpret_cast<const float*>(vb->data.data() + voff);
    d.verts.assign(f, f + static_cast<size_t>(numVertices) * 6u);
    size_t icount = static_cast<size_t>(primCount) * 3u;
    d.indices.assign(ib->data.begin() + startIndex, ib->data.begin() + startIndex + icount);
    g_fs_draws.push_back(d);
}

// effect stubs
static int g_dummyEffect = 0;
void* shaderManagerGetEffect(void*, const char*) { return &g_dummyEffect; }
void* effectGetShaderParameter(Effect*, const std::string& n) { return getParam(n); }
ShaderParameter* effectGetShaderParameterTyped(Effect*, const std::string& n) { return getParam(n); }
ShaderParameter* effectGetShaderParameterBorrowedTyped(Effect*, const std::string& n) { return getParam(n); }
bool effectHasTechnique(void*, const std::string&) { return true; }
bool effectSetTechniqueByName(void*, const std::string&) { return true; }
unsigned int effectCurrentPassCount(void*) { return 64; }
const std::string& effectCurrentTechniqueName(void*) { static std::string s = ""; return s; }
unsigned int effectBegin(void*) { return 0; }
void effectBeginPass(void*, unsigned int index) { g_lastPassIndex = index; }
void effectEnd(void*) {}
int effectRelease(Effect*) { return 0; }
void effectBeginTechniqueStates(void*, const std::string&) {}
void effectEndTechniqueStates(void*, const std::string&) {}
void effectBeginCurrentTechniqueStates(void*) {}
void effectEndCurrentTechniqueStates(void*) {}
void registerDeviceLostResetListener(void*, int) {}
void registerDeviceLostResetListener(DeviceLostResetListener*, int) {}
void unregisterDeviceLostResetListener(void*) {}
void unregisterDeviceLostResetListener(DeviceLostResetListener*) {}
void registerRenderPathListener(RenderPathListener*) {}
void unregisterRenderPathListener(RenderPathListener*) {}
void vertexDeclarationBind(void*) {}
void* vertexDeclarationCreate(const void*) { return reinterpret_cast<void*>(1); }
void vertexDeclarationRelease(void*) {}
}}}

// light manager
namespace dice { namespace hfe { namespace geom {
void lightManagerSetRenderTargetTexture(unsigned int, dice::hfe::dx9rend::EngineTexture*) {}
int hidpiBuildFontTexture(const std::string&, const char*, int, void**, float*) { return 0; }
void hidpiAddPending(void*, void (*)(void*)) {}
void hidpiRemovePending(void*) {}
}}}

// QueueProfiler
namespace dice { namespace hfe { namespace dx9rend {
QueueProfiler::QueueProfiler(const std::string& t) : name(t) {}
QueueProfiler::~QueueProfiler() {}
void QueueProfiler::begin() {}
void QueueProfiler::end() {}
void QueueProfiler::reset() {}
unsigned int QueueProfiler::counter(unsigned int) const { return 0; }
const char* QueueProfiler::counterName(unsigned int) const { return ""; }
}}}

// RenderView stub
class StubView : public IRenderView {
public:
    Mat4 viewMat; Mat4 projMat; float viewport[4];
    int refs = 1;
    StubView() {
        std::memset(viewMat.m, 0, sizeof viewMat.m);
        std::memset(projMat.m, 0, sizeof projMat.m);
        const float world[16] = {2.0f,0.125f,0.0f,0.25f, 0.0f,3.0f,0.0f,0.5f, 0.0f,0.0f,4.0f,0.75f, 0.0f,0.0f,0.0f,1.0f};
        const float proj[16] = {0.5f,0.0f,0.0f,0.0f, 0.0f,0.25f,0.0f,0.0f, 0.0f,0.0f,100.0f,1.0f, 0.0625f,0.125f,2.0f,0.0f};
        std::memcpy(viewMat.m, world, sizeof world);
        std::memcpy(projMat.m, proj, sizeof proj);
        viewport[0]=0; viewport[1]=0; viewport[2]=640; viewport[3]=480;
    }
    void addRef() override { ++refs; }
    int getRef() override { return refs; }
    int release() override { return --refs; }
    void* queryInterface(unsigned int) const override { return const_cast<StubView*>(this); }
    void setViewport(float,float,float,float) override {}
    float* getViewport() override { return viewport; }
    void setAdjustedFov(float) override {}
    void setFov(float) override {}
    float getFov() override { return 1.0f; }
    float getReferenceFov() override { return 1.0f; }
    float getZoom() override { return 1.0f; }
    float getInverseZoom() override { return 1.0f; }
    void setNearPlane(float) override {}
    float getNearPlane() override { return 0.1f; }
    void setFarPlane(float) override {}
    float getFarPlane() override { return 1000.0f; }
    void setAspect(float) override {}
    float getAspect() override { return 1.0f; }
    void setProjectionMode(unsigned int) override {}
    unsigned int getProjectionMode() override { return 0; }
    void setOrthoWidth(float) override {}
    float getOrthoWidth() override { return 1.0f; }
    void setOrthoHeight(float) override {}
    float getOrthoHeight() override { return 1.0f; }
    void setViewMatrix(const float*) override {}
    Mat4* getViewMatrixPtr() override { return &viewMat; }
    Mat4* getInverseViewMatrixPtr() override { return &viewMat; }
    Mat4* getProjectionMatrixPtr() override { return &projMat; }
    Mat4* getProjectionTransposePtr() override { return &projMat; }
    Frustum* getFrustumPtr() override { return nullptr; }
    IRenderView* clone() override { return this; }
    void setFlag42E(bool) override {}
    bool getFlag42E() override { return false; }
    Mat4* getViewProjectionMatrixPtr() override { return &viewMat; }
    Mat4* getCameraMatrixPtr() override { return &viewMat; }
    Mat4* getLinearProjectionMatrixPtr() override { return &projMat; }
    Mat4* getInverseProjectionMatrixPtr() override { return &projMat; }
    void setFlag42F(bool) override {}
    bool getFlag42F() override { return false; }
};
static StubView g_view;
namespace dice { namespace hfe { namespace dx9rend {
IRenderView* rendererGetRenderView() { return &g_view; }
}}}

// renddx9abi
namespace renddx9abi {
void* engineAlloc(unsigned int size) { return std::malloc(size); }
void engineFree(void* p) { std::free(p); }
void logf(const char*, ...) {}
void trace(const char*, const void*, unsigned int) {}
Debug::Debug(dice::hfe::DebugType type, const std::string& file, int line, const std::string& expr)
    : m_type(type), m_file(file), m_expression(expr), m_line(line) {}
Debug::~Debug() {}
}

const unsigned char* stub_buffer_data(void* wrapper, size_t* size) {
    auto it = g_vbs.find(wrapper);
    if (it == g_vbs.end()) { if (size) *size = 0; return nullptr; }
    if (size) *size = it->second->data.size();
    return it->second->data.data();
}
