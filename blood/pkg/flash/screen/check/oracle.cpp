// C++ SwiffRender oracle: runs the real SwiffRender.cpp against a trace of movie draw commands
// and prints the exact draw list at the dx9rend boundary. SwiffFont.cpp is linked separately
// (oracle_font.cpp). Build and trace format are described in README.md beside this file.
#ifndef F6PROBE_STUB_H
#define F6PROBE_STUB_H
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
static inline unsigned long GetEnvironmentVariableA(const char* n, char*, unsigned long){ return 0; }
#define _TRUNCATE ((size_t)-1)
static inline int _snprintf_s(char* buf, size_t n, size_t, const char* fmt, ...) {
    va_list ap; va_start(ap, fmt); int r = vsnprintf(buf, n, fmt, ap); va_end(ap); return r;
}
#endif
#define BF2_IMAGE_RENDDX9 1
#include "Code/BF2/GeomMisc/Debug.h"
#include "Code/BF2/RendDX9/Texture.h"
#include "Code/BF2/Geom/SwiffRender.cpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

extern "C" void* oracle_new_font_renderer();
extern "C" void* oracle_new_font_system();

namespace {

std::string g_fonts_root;
void* g_fr_ptr = 0;
void* g_fs_ptr = 0;

// ---- capture -------------------------------------------------------------
struct EffectState {
    std::map<std::string, std::vector<float>> vals;
    std::map<std::string, std::string> texs;
};
std::map<void*, EffectState> g_es;
std::map<void*, std::string> g_tex_names;
void* g_currentEffect = 0;
void* g_boundVB = 0;
std::string g_currentTechnique;

struct ParamOwner : dice::hfe::dx9rend::ParameterOwner {
    void* effect;
    std::string name;
    ParamOwner(void* e, const std::string& n) : effect(e), name(n) {}
    int getRef() const override { return 1; }
    int addRef() override { return 1; }
    int release() override { return 0; }
    void* getD3DXParam() const override { return const_cast<ParamOwner*>(this); }
    void setD3DXParam(void*) override {}
    bool isParameterUsed() const override { return true; }
    void setValue(const void* data, unsigned int) override {
        std::vector<float>& out = g_es[effect].vals[name];
        unsigned n = (name == "TRANSFORM") ? 16u : 4u;
        out.resize(n);
        std::memcpy(out.data(), data, n * sizeof(float));

    }
    void setBool(unsigned char) override {}
    void setInt(int) override {}
    void setFloat(float) override {}
    void setMatrixPointerArray(const void* const*, unsigned int) override {}
    unsigned int getTypeCode() const override { return 0; }
};

struct TechRec { std::string name; };
struct FakeObj { void** vptr; };

long ret0(void*, ...) { return 0; }

// ID3DXEffect::SetTexture slot index in D3DX9Subset.h (IUnknown 3 + ID3DXBaseEffect 49).
const int kSetTextureSlot = 52;

long fxSetTextureStub(void*, void* handle, void* texture) {
    ParamOwner* p = static_cast<ParamOwner*>(handle);
    if (p) {
        std::string name;
        auto it = g_tex_names.find(texture);
        if (it != g_tex_names.end()) name = it->second;
        g_es[p->effect].texs[p->name] = name;
    }
    return 0;
}

void* fakeVtable[128];
FakeObj fakeFx;
FakeObj fakeHost;
FakeObj fakeCM;
FakeObj fakeEvent;
FakeObj fakeDevice;
FakeObj fakeSM;
void* smVt[120];
void* hostVt[400];
void* cmVt[80];
void* evVt[80];
void* devVt[200];

long getViewportStub(void*, void* vp) {
    if (vp) {
        unsigned* p = static_cast<unsigned*>(vp);
        p[0] = 0; p[1] = 0; p[2] = 800; p[3] = 600; p[4] = 0; p[5] = 0x3f800000u;
    }
    return 0;
}

std::string lowerStr(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

const std::vector<float>& curVals(const char* name, unsigned n) {
    static std::vector<float> zero;
    auto eit = g_es.find(g_currentEffect);
    if (eit != g_es.end()) {
        auto vit = eit->second.vals.find(name);
        if (vit != eit->second.vals.end() && vit->second.size() >= n) return vit->second;
    }
    zero.assign(n, 0.0f);
    return zero;
}

std::string curTex(const char* name) {
    auto eit = g_es.find(g_currentEffect);
    if (eit != g_es.end()) {
        auto tit = eit->second.texs.find(name);
        if (tit != eit->second.texs.end()) return tit->second;
    }
    return "";
}

void printBits(float v) { unsigned b; std::memcpy(&b, &v, 4); std::printf(" %08x", b); }

struct FakeVB {
    float* data;
    unsigned stride;
    unsigned count;
};
std::map<void*, FakeVB*> g_vbs;

void printTris(const FakeVB* vb, unsigned firstVertex, unsigned vertexCount);
void printGlyphs(const FakeVB* vb, unsigned firstVertex, unsigned vertexCount);
void printLinesUP(const void* data, unsigned vertexCount, unsigned stride);

std::string lower_no_code(const char* p) { return lowerStr(p ? p : ""); }

// ---- dx9rend stubs -------------------------------------------------------
} // namespace

namespace dice { namespace hfe { namespace dx9rend {

void* g_shaderManager = 0;
void* g_stateManager = 0;
void* g_deviceCaps = 0;
void* g_rendererBase = 0;
namespace Ra { unsigned char g_anyEffectCompiled = 0; }

void ShaderParameter::setValue(const void* data, unsigned int count) {
    if (m_owner) m_owner->setValue(data, count);
}
int ShaderParameter::getRef() const { return m_refCount; }
int ShaderParameter::addRef() { ++m_refCount; return m_refCount; }
int ShaderParameter::release() { --m_refCount; return m_refCount; }
void* ShaderParameter::getD3DXParam() const { return m_owner ? m_owner->getD3DXParam() : 0; }
void ShaderParameter::setD3DXParam(void* h) { if (m_owner) m_owner->setD3DXParam(h); }
bool ShaderParameter::isParameterUsed() const { return m_owner ? m_owner->isParameterUsed() : false; }
void ShaderParameter::setBool(unsigned char v) { if (m_owner) m_owner->setBool(v); }
void ShaderParameter::setInt(int v) { if (m_owner) m_owner->setInt(v); }
void ShaderParameter::setFloat(float v) { if (m_owner) m_owner->setFloat(v); }
void ShaderParameter::setMatrixPointerArray(const void* const* m, unsigned int n) { if (m_owner) m_owner->setMatrixPointerArray(m, n); }
unsigned int ShaderParameter::getTypeCode() const { return m_owner ? m_owner->getTypeCode() : 0; }
ShaderParameter::ShaderParameter(ParameterOwner* owner) : m_refCount(1), m_owner(owner) { if (m_owner) m_owner->addRef(); }
ShaderParameter::~ShaderParameter() {}
void ShaderParameter::setOwner(ParameterOwner* owner) { m_owner = owner; if (m_owner) m_owner->addRef(); }

unsigned int* deviceCapsCopyDriverVersion(unsigned int* out) { if (out) out[0] = 0; return out; }

void* shaderManagerGetEffect(void*, const char* name) {
    static std::map<std::string, void*> effects;
    std::string key = name ? name : "";
    auto it = effects.find(key);
    if (it == effects.end()) {
        void* p = (void*)(uintptr_t)(0x1000 + effects.size() * 0x100);
        effects[key] = p;
        return p;
    }
    return it->second;
}
void* effectGetShaderParameter(Effect* effect, const std::string& name) {
    return new ShaderParameter(new ParamOwner(effect, name));
}
void* effectFindTechniqueRecord(void*, const char* name) {
    return new TechRec{ name ? name : "" };
}
void effectSetTechniqueRecord(void*, void* record) {
    if (record) g_currentTechnique = static_cast<TechRec*>(record)->name;
}
unsigned int effectBegin(void* effect) { g_currentEffect = effect; return 1; }
void effectBeginPass(void*, unsigned int) {}
void effectEnd(void*) {}
void* effectD3dxHandle(void*) { return &fakeFx; }
int effectRelease(Effect*) { return 0; }
int bufferManagerSwapPool(int value) { return value; }
void* bufferManagerCreateVertexBuffer(unsigned int count, unsigned int stride,
                                      unsigned int, const char*) {
    FakeVB* vb = new FakeVB;
    vb->stride = stride;
    vb->count = count;
    vb->data = (float*)std::calloc((size_t)count * stride, 1);
    return vb;
}
void bufferManagerRemoveVertexBuffer(void*) {}
void* vertexBufferLock(void* wrapper, unsigned int offsetVerts, unsigned int, unsigned int) {
    FakeVB* vb = static_cast<FakeVB*>(wrapper);
    return vb ? (void*)((char*)vb->data + (size_t)offsetVerts * vb->stride) : 0;
}
bool vertexBufferUnlock(void*) { return true; }
void vertexBufferBindStream(void* wrapper, unsigned int) { g_boundVB = wrapper; }
void vertexBufferRelease(void*) {}
void* vertexDeclarationCreate(const void*) { return (void*)0x2001; }
void vertexDeclarationBind(void*) {}
void vertexDeclarationRelease(void*) {}
void stateManagerPush() {}
void stateManagerPop() {}

void rendererDrawPrimitive(unsigned int primCount, unsigned int type, unsigned int startVertex) {
    FakeVB* vb = static_cast<FakeVB*>(g_boundVB);
    if (!vb) return;
    unsigned vertexCount = 0;
    if (type == 5) vertexCount = primCount + 2;      // D3DPT_TRIANGLESTRIP
    else if (type == 4) vertexCount = primCount * 3; // D3DPT_TRIANGLELIST
    else return;
    if (vb->stride == 16) printTris(vb, startVertex, vertexCount);
    else if (vb->stride == 24) printGlyphs(vb, startVertex, vertexCount);
    else if (vb->stride == 12 && g_currentTechnique == "SelectionQuad") {
        // Selection quad draw: transform/diffuse from the Font effect parameters.
        std::printf("Q tf");
        const std::vector<float>& tf = curVals("TRANSFORM", 16);
        for (int i = 0; i < 16; ++i) printBits(tf[i]);
        std::printf(" c");
        const std::vector<float>& df = curVals("DIFFUSE", 4);
        for (int i = 0; i < 4; ++i) printBits(df[i]);
        std::printf("\n");
    }
}

void rendererDrawPrimitiveUP(unsigned int primCount, const void* data, unsigned int stride,
                             unsigned int type) {
    if (type == 3) printLinesUP(data, primCount + 1, stride);
}

bool rendererBeginScene(const unsigned int*, bool) { return true; }
bool rendererEndScene() { return true; }
bool rendererPresent(unsigned int) { return true; }
bool resourceManagerIsReady() { return true; }
void resourceManagerSetReady(unsigned char) {}
bool deviceCapsIsNvidia() { return false; }
EngineTexture* textureCtor(void* storage) {
    EngineTexture* tex = static_cast<EngineTexture*>(storage);
    std::memset(tex, 0, sizeof(EngineTexture));
    return tex;
}
bool textureAttach(EngineTexture* tex, IDirect3DBaseTexture9* d3d, const unsigned int desc[7]) {
    tex->baseTexture = d3d;
    tex->refCount = 1;
    tex->width = desc[0]; tex->height = desc[1];
    tex->depth = desc[2]; tex->mipLevels = desc[3]; tex->format = desc[4];
    return true;
}
void textureReleaseRef(EngineTexture*& tex) { tex = 0; }
void registerDeviceLostResetListener(DeviceLostResetListener*, int) {}
void unregisterDeviceLostResetListener(DeviceLostResetListener*) {}
void registerDeviceLostResetListener(void*, int) {}
void unregisterDeviceLostResetListener(void*) {}
int readIntSetting(const char*, int def) { return def; }
void readStringSetting(const char*, std::string& out) { out.clear(); }
void pathToLower(std::string& s) { s = lowerStr(s); }

void* textureManagerGetTexture(const std::string& name) {
    static std::map<std::string, void*> cache;
    std::string low = lowerStr(name);
    auto it = cache.find(low);
    if (it != cache.end()) return it->second;
    // EngineTexture layout: vptr, refCount, baseTexture at +8.
    void* base = (void*)(uintptr_t)(0x800000 + g_tex_names.size() * 0x10);
    g_tex_names[base] = low;
    void* mem = std::calloc(1, 128);
    ((void**)mem)[2] = base;
    cache[low] = mem;
    return mem;
}

void* renderDevice() { return &fakeDevice; }

} // namespace dx9rend

namespace geom {
void videoDoFrame(void*) {}
bool videoOpen(void*, const char*) { return false; }
bool videoPathEquals(void*, const std::string&) { return false; }
void* videoFrameD3DTexture(void*) { return 0; }
void* videoAcquireFrame(void*) { return 0; }
void* videoTargetD3DTexture(void*) { return 0; }
} // namespace geom

} // namespace hfe
} // namespace dice

namespace renddx9abi {
void* engineAlloc(unsigned int size) { return std::calloc(1, size ? size : 1); }
void engineFree(void* p) { std::free(p); }
void logf(const char*, ...) {}
Debug::Debug(dice::hfe::DebugType, const std::string&, int, const std::string&) {}
Debug::~Debug() {}
EngineFileData readEngineFile(const char* path) {
    EngineFileData f;
    std::string rel = lowerStr(path ? path : "");
    if (rel.compare(0, 6, "fonts/") == 0) rel = rel.substr(6);
    std::string full = g_fonts_root + "/" + rel;
    std::ifstream in(full, std::ios::binary);
    if (!in) return f;
    in.seekg(0, std::ios::end);
    std::streamoff n = in.tellg();
    in.seekg(0, std::ios::beg);
    if (n <= 0) return f;
    unsigned char* data = (unsigned char*)std::malloc((size_t)n);
    in.read((char*)data, n);
    f.data = data;
    f.size = (unsigned int)n;
    return f;
}
void freeEngineFile(EngineFileData& f) { std::free(f.data); f.data = 0; f.size = 0; }
bool EngineStream::open(const std::string&, int, int, unsigned int) { return false; }
void EngineStream::close() {}
unsigned int EngineStream::read(void*, unsigned int) { return 0; }
int EngineStream::seek(int, int) { return 0; }
int EngineStream::getSize() { return 0; }
bool EngineStream::readWideLine(std::u16string&, unsigned short) { return true; }
} // namespace renddx9abi

// Global singletons used by SwiffRender.cpp / SwiffFont.cpp.
namespace dice { namespace hfe {
IClassManager* classManager = 0;
EventManager* eventManager = 0;
SettingsRepostitory* settings = 0;
::renddx9abi::HostFileManager* fileManager = 0;
std::wstring makeWide(const std::string& s) {
    std::wstring out;
    for (unsigned char c : s) out.push_back((wchar_t)c);
    return out;
}
}}


// D3DX and engine stream helpers required at link time.
extern "C" HRESULT WINAPI D3DXCreateTexture(IDirect3DDevice9*, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9** t) { if (t) *t = 0; return 0; }
extern "C" HRESULT WINAPI D3DXCreateTextureFromFileInMemory(IDirect3DDevice9*, LPCVOID, UINT, IDirect3DTexture9** t) { if (t) *t = 0; return 0; }
extern "C" HRESULT WINAPI D3DXGetImageInfoFromFileInMemory(LPCVOID, UINT, D3DXIMAGE_INFO* info) { if (info) std::memset(info, 0, sizeof(*info)); return 0; }
extern "C" HRESULT WINAPI D3DXLoadSurfaceFromMemory(IDirect3DSurface9*, const PALETTEENTRY*, const RECT*, LPCVOID, D3DFORMAT, UINT, const PALETTEENTRY*, const RECT*, DWORD, D3DCOLOR) { return 0; }
D3DXMATRIX* WINAPI D3DXMatrixMultiply(D3DXMATRIX* out, const D3DXMATRIX* a, const D3DXMATRIX* b) {
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            (&out->_11)[i * 4 + j] = (&a->_11)[i * 4] * (&b->_11)[j]
                + (&a->_11)[i * 4 + 1] * (&b->_11)[4 + j]
                + (&a->_11)[i * 4 + 2] * (&b->_11)[8 + j]
                + (&a->_11)[i * 4 + 3] * (&b->_11)[12 + j];
    return out;
}

// ---- print helpers (after all types are available) -----------------------
namespace {
void printTris(const FakeVB* vb, unsigned firstVertex, unsigned vertexCount) {
    std::printf("T %s tex=%s:%dx%d tf", g_currentTechnique.c_str(), curTex("TEXTURE").c_str(), 0, 0);
    const std::vector<float>& tf = curVals("TRANSFORM", 16);
    for (int i = 0; i < 16; ++i) printBits(tf[i]);
    std::printf(" df");
    const std::vector<float>& df = curVals("DIFFUSE", 4);
    for (int i = 0; i < 4; ++i) printBits(df[i]);
    std::printf(" s");
    const std::vector<float>& ts = curVals("TEXGENS", 4);
    for (int i = 0; i < 4; ++i) printBits(ts[i]);
    std::printf(" t");
    const std::vector<float>& tt = curVals("TEXGENT", 4);
    for (int i = 0; i < 4; ++i) printBits(tt[i]);
    std::printf(" n=%u", vertexCount);
    for (unsigned i = 0; i < vertexCount; ++i) {
        const float* v = vb->data + ((size_t)(firstVertex + i) * 16 + 0) / 4;
        const float* p = (const float*)((const char*)vb->data + (size_t)(firstVertex + i) * 16);
        unsigned col;
        std::memcpy(&col, (const char*)p + 12, 4);
        std::printf(" %08x,%08x,%08x,%08x", *(const unsigned*)(p + 0), *(const unsigned*)(p + 1), *(const unsigned*)(p + 2), col);
        (void)v;
    }
    std::printf("\n");
}

void printGlyphs(const FakeVB* vb, unsigned firstVertex, unsigned vertexCount) {
    std::printf("G %s tex=%s n=%u", g_currentTechnique.c_str(), curTex("TEXTURE").c_str(), vertexCount);
    for (unsigned i = 0; i < vertexCount; ++i) {
        const char* p = (const char*)vb->data + (size_t)(firstVertex + i) * 24;
        float x, y, z, u, v; unsigned col;
        std::memcpy(&x, p, 4); std::memcpy(&y, p + 4, 4); std::memcpy(&z, p + 8, 4);
        std::memcpy(&col, p + 12, 4);
        std::memcpy(&u, p + 16, 4); std::memcpy(&v, p + 20, 4);
        std::printf(" %08x,%08x,%08x,%08x,%08x,%08x", *(const unsigned*)p, *(const unsigned*)(p + 4), *(const unsigned*)(p + 8), col, *(const unsigned*)(p + 16), *(const unsigned*)(p + 20));
    }
    std::printf("\n");
}

void printLinesUP(const void* data, unsigned vertexCount, unsigned stride) {
    std::printf("L tf");
    const std::vector<float>& tf = curVals("TRANSFORM", 16);
    for (int i = 0; i < 16; ++i) printBits(tf[i]);
    std::printf(" df");
    const std::vector<float>& df = curVals("DIFFUSE", 4);
    for (int i = 0; i < 4; ++i) printBits(df[i]);
    std::printf(" n=%u", vertexCount);
    for (unsigned i = 0; i < vertexCount; ++i) {
        const char* p = (const char*)data + (size_t)i * stride;
        float x, y, z;
        std::memcpy(&x, p, 4); std::memcpy(&y, p + 4, 4); std::memcpy(&z, p + 8, 4);
        std::printf(" %08x,%08x,%08x", *(const unsigned*)p, *(const unsigned*)(p + 4), *(const unsigned*)(p + 8));
    }
    std::printf("\n");
}

float bitsToF(const std::string& hex) {
    unsigned long v = std::strtoul(hex.c_str(), nullptr, 16);
    float f;
    unsigned u = (unsigned)v;
    std::memcpy(&f, &u, 4);
    return f;
}

long cmGetSingleton(void*, const std::string* name) {
    std::string n = name ? *name : "";
    if (n == "FontRenderer") return (long)g_fr_ptr;
    if (n == "FontSystem") return (long)g_fs_ptr;
    if (n == "SwiffHost") return (long)&fakeHost;
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: oracle_f6 <trace> <fonts_dir>\n");
        return 2;
    }
    g_fonts_root = argv[2];
    for (int i = 0; i < 128; ++i) fakeVtable[i] = (void*)ret0;
    fakeVtable[kSetTextureSlot] = (void*)fxSetTextureStub;
    fakeFx.vptr = fakeVtable;
    for (int i = 0; i < 400; ++i) hostVt[i] = (void*)ret0;
    fakeHost.vptr = hostVt;
    for (int i = 0; i < 80; ++i) { cmVt[i] = (void*)ret0; evVt[i] = (void*)ret0; }
    cmVt[19] = (void*)cmGetSingleton;
    fakeCM.vptr = cmVt;
    fakeEvent.vptr = evVt;
    for (int i = 0; i < 200; ++i) devVt[i] = (void*)ret0;
    devVt[47] = (void*)getViewportStub;
    fakeDevice.vptr = devVt;
    for (int i = 0; i < 120; ++i) smVt[i] = (void*)ret0;
    fakeSM.vptr = smVt;
    dice::hfe::dx9rend::g_stateManager = &fakeSM;

    dice::hfe::classManager = (dice::hfe::IClassManager*)&fakeCM;
    dice::hfe::eventManager = (dice::hfe::EventManager*)&fakeEvent;
    g_fr_ptr = oracle_new_font_renderer();
    g_fs_ptr = oracle_new_font_system();

    using namespace dice::hfe::geom;
    dice::hfe::geom::fontRendererInit(g_fr_ptr);
    void* storage = std::calloc(1, 0x4000);
    SwiffRender* s = swiffRenderConstruct(storage);
    s->swiffHost = &fakeHost;
    s->fontRenderer = g_fr_ptr;
    s->scaleX = 1.0f; s->scaleY = 1.0f;
    using namespace dice::hfe::dx9rend;
    s->effect = shaderManagerGetEffect(g_shaderManager, "Swiff");
    s->paramTransform = effectGetShaderParameter(static_cast<dice::hfe::dx9rend::Effect*>(s->effect), std::string("TRANSFORM"));
    s->paramDiffuse = effectGetShaderParameter(static_cast<dice::hfe::dx9rend::Effect*>(s->effect), std::string("DIFFUSE"));
    s->paramTexGenS = effectGetShaderParameter(static_cast<dice::hfe::dx9rend::Effect*>(s->effect), std::string("TEXGENS"));
    s->paramTexGenT = effectGetShaderParameter(static_cast<dice::hfe::dx9rend::Effect*>(s->effect), std::string("TEXGENT"));
    s->paramTexture = effectGetShaderParameter(static_cast<dice::hfe::dx9rend::Effect*>(s->effect), std::string("TEXTURE"));
    const char* names[9] = { 0, "TS0", "TS1", "TS2", "TS3", "Shape", "ShapeTextureWrap", "ShapeTextureClamp", "Line" };
    s->techRecord[0] = 0;
    for (int i = 1; i <= 8; ++i)
        s->techRecord[i] = effectFindTechniqueRecord(s->effect, names[i]);
    s->decl = vertexDeclarationCreate(0);
    for (int i = 0; i < 3; ++i)
        s->vb[i] = bufferManagerCreateVertexBuffer(10002, 16, 0x208, "SWIFF_VBS");
    SwiffTextureRecord* r0 = new SwiffTextureRecord();
    r0->id = 0; r0->texture = 0; r0->video = 0; r0->name = ""; r0->refCount = 1; r0->width = 0; r0->height = 0;
    s->registry.slots.push_back(r0);

    std::ifstream in(argv[1]);
    std::string line;
    int curW = 0, curH = 0;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::istringstream ss(line);
        std::string cmd;
        ss >> cmd;
        if (cmd == "CONFIG") {
            int w, h; std::string sx, sy;
            ss >> w >> h >> sx >> sy;
            s->movieWidth = (unsigned)w;
            s->movieHeight = h;
            s->scaleX = bitsToF(sx);
            s->scaleY = bitsToF(sy);
        } else if (cmd == "END") {
            sr_endDisplay(s);
        } else if (cmd == "BEGIN") {
            std::string bg, dummy; int vx, vy, vw, vh; std::string xmin, xmax, ymin, ymax;
            ss >> bg >> vx >> vy >> vw >> vh >> xmin >> xmax >> ymin >> ymax;
            sr_beginDisplay(s, (int)std::strtoul(bg.c_str(), nullptr, 10), vx, vy, vw, vh,
                bitsToF(xmin), bitsToF(xmax), bitsToF(ymin), bitsToF(ymax));
        } else if (cmd == "MESH") {
            int depth; std::string ntok; ss >> depth >> ntok;
            int n = std::atoi(ntok.c_str() + 2);
            std::string kind; ss >> kind;
            unsigned color = 0;
            float bm[6] = {0};
            int wrap = 0;
            if (kind == "color") { std::string c; ss >> c; color = (unsigned)std::strtoul(c.c_str(), nullptr, 10); }
            else if (kind == "bmp") {
                int bid; std::string wr;
                ss >> bid >> wr;
                wrap = std::atoi(wr.c_str());
                for (int i = 0; i < 6; ++i) { std::string t; ss >> t; bm[i] = bitsToF(t); }
            }
            std::string mktok, cxtok; ss >> mktok;
            float m6[6]; for (int i = 0; i < 6; ++i) { std::string t; ss >> t; m6[i] = bitsToF(t); }
            ss >> cxtok;
            float cx[8]; for (int i = 0; i < 8; ++i) { std::string t; ss >> t; cx[i] = bitsToF(t); }
            std::vector<short> coords(n * 2);
            for (int i = 0; i < n * 2; ++i) { int v; ss >> v; coords[i] = (short)v; }
            sr_setCxform(s, cx);
            sr_setTransform(s, m6);
            sr_recordStat(s, depth);
            if (kind == "color") sr_fillStyleColor(s, 0, color);
            else if (kind == "bmp") sr_setTexture(s, 0, 0, 0, 0, bm, wrap);
            else sr_fillStyleDisable(s, 0);
            sr_drawVertices(s, coords.data(), (unsigned)n);
        } else if (cmd == "LINE") {
            int depth; std::string ctok, wtoken; unsigned color; std::string c, wb;
            ss >> depth >> ctok >> c >> wtoken >> wb;
            color = (unsigned)std::strtoul(c.c_str(), nullptr, 10);
            float width = bitsToF(wb);
            std::string mktok; ss >> mktok;
            float m6[6]; for (int i = 0; i < 6; ++i) { std::string t; ss >> t; m6[i] = bitsToF(t); }
            std::string cxtok; ss >> cxtok;
            float cx[8]; for (int i = 0; i < 8; ++i) { std::string t; ss >> t; cx[i] = bitsToF(t); }
            std::string ntok; ss >> ntok;
            int n = std::atoi(ntok.c_str() + 2);
            std::vector<short> coords(n * 2);
            for (int i = 0; i < n * 2; ++i) { int v; ss >> v; coords[i] = (short)v; }
            sr_setCxform(s, cx);
            sr_setTransform(s, m6);
            sr_recordStat(s, depth);
            sr_lineStyleColor(s, color);
            unsigned wbits; std::memcpy(&wbits, &width, 4);
            sr_lineStyleWidth(s, wbits);
            sr_drawLineStrip(s, coords.data(), (unsigned)n);
        } else if (cmd == "MASK_BEGIN") {
            sr_beginMask(s);
        } else if (cmd == "MASK_END") {
            sr_endMask(s);
        } else if (cmd == "MASK_DISABLE") {
            sr_disableMask(s);
        } else if (cmd == "TEXT") {
            std::string tok, px, size, color, align, font; std::string mktok, texthex;
            ss >> px >> size >> color >> align >> font >> mktok;
            float m6[6]; for (int i = 0; i < 6; ++i) { std::string t; ss >> t; m6[i] = bitsToF(t); }
            ss >> texthex;
            int heightPx = std::atoi(px.c_str() + 3);
            float sz = bitsToF(size.substr(5));
            unsigned col = (unsigned)std::strtoul(color.c_str() + 6, nullptr, 10);
            int al = std::atoi(align.c_str() + 6);
            std::string fname = font.substr(5);
            std::string hex = texthex.substr(5);
            std::wstring wt;
            for (size_t i = 0; i + 1 < hex.size(); i += 2) {
                unsigned b = (unsigned)std::strtoul(hex.substr(i, 2).c_str(), nullptr, 16);
                if (b < 0x80) wt.push_back((wchar_t)b);
            }
            sr_setTransform(s, m6);
            void* fontObj = sr_createFont(s, fname.c_str(), heightPx);
            if (fontObj) {
                sr_fontSetSize(s, fontObj, sz, al);
                sr_fontForward16(s, fontObj, wt.c_str());
                sr_fontSetField104(s, fontObj, 0);
                sr_drawGlyphBitmap(s, fontObj, m6, col, 0);
                sr_releaseFontHandle(s, fontObj);
            }
        }
    }
    std::fflush(stdout);
    return 0;
}
