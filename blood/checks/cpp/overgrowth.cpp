#include "Geom/Overgrowth/OverGrowth.h"
#include "Geom/Overgrowth/OverGrowthCell.h"
#include "Scene/Object/ObjectManager.h"
#include "Scene/Object/ObjectTypes/Base/ObjectTemplateManager.h"
#include "Geom/GeometryTemplateManager.h"
#include "Game/Objects/IObject.h"
#include "Game/Objects/IObjectTemplate.h"
#include "Game/Objects/ObjectLayoutAccess.h"
#include <map>
// The engine's own UndergrowthSystem, built from Code/BF2/Geom/UndergrowthSystem*.cpp, driven over
// chosen cells. Stand-ins are the renderer's host seams: files come from a plain folder, geometry
// buffers write into our memory, and the terrain is the real HeightmapCluster over the map's raw maps.
// usage: undergrowth LEVEL_DIR CELLS_FILE OUT_BIN      (LEVEL_DIR ends with '/')
// Prints one line per cell; writes the patch vertex and index bytes to OUT_BIN.
#include "Geom/UndergrowthSystem.h"
#include "Geom/Terrain.h"
#include "Geom/MeshTemplate.h"
#include "Physics/Heightmap.h"
#include "Physics/HeightmapCluster.h"
#include "IO/File/IFileSystem.h"
#include "IO/Stream/IStream.h"
#include "Core/ClassManager.h"
#include "Core/StringUtil.h"
#include "RendDX9/RendDX9Base.h"
#include "RendDX9/ShaderParameter.h"
#include "RendDX9/Texture.h"
#include "RendDX9/TextureAtlas/TextureAtlas.h"
#include "RendDX9/QueueProfiler.h"
#include "RendDX9Abi/PluginEntry.h"
#include "Game/Utility/Vars.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <new>
#include <string>
#include <vector>

using namespace dice::hfe;

namespace dice { namespace hfe {
IClassManager* classManager = nullptr;
::renddx9abi::HostFileManager* fileManager = nullptr;
SettingsRepostitory* settings = nullptr;
}}

// Engine heap and logging.
namespace renddx9abi {
void* engineAlloc(unsigned int size) { return std::malloc(size ? size : 1); }
void  engineFree(void* p) { std::free(p); }
void  logf(const char*, ...) {}
}

// Vars, asked for by HeightmapCluster.cpp at start.
int* dice::hfe::Vars::getInt(const char*, int fallback) { return new int(fallback); }
float* dice::hfe::Vars::getFloat(const char*, float fallback) { return new float(fallback); }

static std::vector<unsigned char> readWhole(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<unsigned char>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

namespace {
class MemStream : public io::IStream {
public:
    MemStream(std::vector<unsigned char> bytes) : m_bytes(std::move(bytes)), m_at(0) {}
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 0; }
    void* queryInterface(unsigned int) const override { return const_cast<MemStream*>(this); }
    unsigned int read(void* buffer, unsigned int size) override {
        const size_t left = m_bytes.size() - m_at;
        const unsigned int n = static_cast<unsigned int>(left < size ? left : size);
        std::memcpy(buffer, m_bytes.data() + m_at, n);
        m_at += n;
        return n;
    }
    unsigned int write(const void*, unsigned int) override { return 0; }
    int skip(unsigned int offset) override { m_at += offset; return 0; }
    int getAvailableBytes() override { return static_cast<int>(m_bytes.size() - m_at); }
    io::IStream* clone() override { return new MemStream(m_bytes); }
    bool canRead() override { return true; }
    bool canWrite() override { return false; }
    std::vector<unsigned char> m_bytes;
    size_t m_at;
};

static std::string resolvePath(const std::string& name) {
    std::string s = name;
    for (char& c : s) if (c == '\\') c = '/';
    const std::string prefix = "levels/";
    if (s.compare(0, prefix.size(), prefix) == 0) {
        size_t a = s.find('/', prefix.size());
        if (a != std::string::npos) {
            size_t b = s.find('/', a + 1);
            if (b != std::string::npos) s = s.substr(b + 1);
        }
    }
    const size_t slash = s.find_last_of('/');
    std::string out = slash == std::string::npos ? "" : s.substr(0, slash + 1);
    std::string base = slash == std::string::npos ? s : s.substr(slash + 1);
    for (char& c : base) if (c >= 'A' && c <= 'Z') c += 32;
    return out + base;
}

class FakeFileManager : public io::IFileManager {
public:
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 0; }
    void* queryInterface(unsigned int) const override { return const_cast<FakeFileManager*>(this); }
    bool isLastFileOpenedFromArchive() const override { return false; }
    io::IStream* open(const std::string& name, io::FileMode, io::FileAccess, unsigned int) override {
        const std::string path = resolvePath(name);
        std::ifstream test(path, std::ios::binary);
        if (!test) return nullptr;
        return new MemStream(readWhole(path));
    }
    bool fileExists(const std::string& name) override { return std::ifstream(resolvePath(name)).good(); }
    bool deleteFile(const std::string&) override { return false; }
    bool moveFile(const std::string&, const std::string&) override { return false; }
    bool copyFile(const std::string&, const std::string&, bool) override { return false; }
    bool readFile(const std::string& name, void* buffer, unsigned int size, unsigned int& bytesRead) override {
        std::ifstream in(resolvePath(name), std::ios::binary);
        if (!in) { bytesRead = 0; return false; }
        in.read(static_cast<char*>(buffer), size);
        bytesRead = static_cast<unsigned int>(in.gcount());
        return true;
    }
    bool writeFile(const std::string&, const void*, unsigned int, bool) override { return false; }
    int findFiles(const std::string&, bool, std::list<io::FileInfo>&) override { return 0; }
    bool getFileInfo(const std::string& name, io::FileInfo& out) override {
        std::ifstream in(resolvePath(name), std::ios::binary | std::ios::ate);
        if (!in) return false;
        out.name = name;
        out.isDirectory = false;
        out.size = static_cast<unsigned int>(in.tellg());
        return true;
    }
    bool compareFileTime(const std::string&, const std::string&) override { return false; }
    bool getFullFileName(std::string&) override { return false; }
    void update() override {}
    const std::string& getHomeSubstitution() const override { return m_empty; }
    const std::string& getRootSubstitution() const override { return m_empty; }
    void setBaseSystem(io::IFileSystem*) override {}
    io::IFileSystem* getBaseSystem() override { return nullptr; }
    io::IStream* openwin32(const std::string&, io::FileMode, io::FileAccess, unsigned int) override { return nullptr; }
    void addArchiveHandler(io::IArchiveHandler*) override {}
    void removeArchiveHandler(io::IArchiveHandler*) override {}
    bool addPathOverload(const std::string&, const std::string&) override { return false; }
    bool removePathOverload(const std::string&, const std::string&) override { return false; }
    bool addMergeDirectory(const std::string&, const std::string&) override { return false; }
    bool removeMergeDirectory(const std::string&) override { return false; }
    io::IArchive* openArchive(const std::string&, int, bool) override { return nullptr; }
    void permitMountArchives(bool) override {}
    io::IArchive* mountArchive(const std::string&, const std::string&, bool) override { return nullptr; }
    bool unmountArchive(const std::string&) override { return false; }
    void unmountAllArchives() override {}
    void getAllArchives(std::vector<io::IArchive*>&) override {}
    bool hasMountedArchives() const override { return false; }
    std::string stripModPath(const std::string&) override { return ""; }
    void* getPathList() const override { return nullptr; }
    void addPath(const std::string&) override {}
    void removePath(const std::string&) override {}
    void removeAllPaths() override {}
    void getWritePath(const std::string&, std::string&) override {}
    int getFileResolveMode() const override { return 0; }
    void setFileResolveMode(int) override {}
    std::string fileExistsEx(const std::string&, bool) override { return ""; }
    std::string fileExistsEx2(const std::string&) override { return ""; }
    void setModPaths(std::vector<std::string>) override {}
    std::string m_empty;
};

class FakeClassManager : public IClassManager {
public:
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 0; }
    void* queryInterface(unsigned int) const override { return const_cast<FakeClassManager*>(this); }
    void registerServer(IClassServer*) override {}
    void unregisterServer(IClassServer*) override {}
    void setDefaultClass(unsigned int, unsigned int) override {}
    bool getDefaultClass(unsigned int, unsigned int&) override { return false; }
    bool getClassName(unsigned int, std::string&) override { return false; }
    bool getClassID(const std::string&, unsigned int&) override { return false; }
    IBase* createInstance(unsigned int, IBase*) override { return nullptr; }
    IBase* createInstance(unsigned int, unsigned int, IBase*) override { return nullptr; }
    IBase* createInstance(std::string, unsigned int, IBase*) override { return nullptr; }
    bool setSingletonClass(const std::string&, unsigned int) override { return false; }
    bool getSingletonClass(const std::string&, unsigned int&) override { return false; }
    void registerSingleton(const SingletonRegInfo&) override {}
    void unregisterSingleton(const std::string&) override {}
    IBase* getSingleton(const std::string& name) override {
        if (name == "HeightmapCluster") return reinterpret_cast<IBase*>(m_cluster);
        return nullptr;
    }
    void* getSingletonAs(const std::string& name, unsigned int) override {
        if (name == "Terrain") return static_cast<void*>(m_terrain);
        return nullptr;
    }
    void registerSimpleSingleton(const std::string&, void*) override {}
    void unregisterSimpleSingleton(const std::string&) override {}
    void* getSimpleSingleton(const std::string&) const override { return nullptr; }
    std::string getPrintableSingletonList() const override { return ""; }
    void getAllClassIncludingSubstring(const std::string&, std::vector<std::string>&) const override {}
    void initSingletons() override {}
    world::HeightmapCluster* m_cluster = nullptr;
    geom::Terrain* m_terrain = nullptr;
};
}

namespace dice { namespace hfe {
namespace dx9rend {
void* g_bufferManager = reinterpret_cast<void*>(1);
void* g_shaderManager = reinterpret_cast<void*>(1);
void* g_rendererBase = nullptr;
void* g_ObjectDrawer = nullptr;
IBase* g_ObjectDrawerBase = nullptr;

std::vector<unsigned char> g_vertexBuffer, g_indexBuffer;
const unsigned char* g_vertexBufferLockData() { return g_vertexBuffer.data(); }
const unsigned char* g_indexBufferLockData() { return g_indexBuffer.data(); }
void* createVertexBuffer(void*, unsigned int, unsigned int, const std::string&, unsigned int) { return reinterpret_cast<void*>(0x10); }
void* bufferManagerCreateIndexBuffer(unsigned int, unsigned int, unsigned int) { return reinterpret_cast<void*>(0x20); }
void vertexBufferRelease(void*) {}
void indexBufferRelease(void*) {}
void* vertexBufferLock(void*, unsigned int, unsigned int, unsigned int) {
    g_vertexBuffer.assign(1 << 22, 0);
    return g_vertexBuffer.data();
}
bool vertexBufferUnlock(void*) { return true; }
void* indexBufferLock(void*, unsigned int, unsigned int, unsigned int) {
    g_indexBuffer.assign(1 << 22, 0);
    return g_indexBuffer.data();
}
bool indexBufferUnlock(void*) { return true; }
int textureManagerSwapDefaultMipClass(int) { return 0; }
TextureAtlas* textureAtlasCtor(void* storage) { return static_cast<TextureAtlas*>(storage); }
void textureAtlasDtor(TextureAtlas*) {}
bool textureAtlasLoadTAI(TextureAtlas*, const std::string&) { return true; }
void textureAtlasCollectPages(TextureAtlas*, std::vector<EngineTexture*>&) {}
void textureAtlasCollectNames(TextureAtlas*, std::vector<std::string>&) {}
void* shaderManagerGetEffect(void*, const char*) { return nullptr; }
int effectRelease(Effect*) { return 0; }
ShaderParameter* effectGetShaderParameterBorrowedTyped(Effect*, const std::string&) {
    static ShaderParameter* parameter = reinterpret_cast<ShaderParameter*>(new unsigned char[sizeof(ShaderParameter) + 64]());
    return parameter;
}
void textureAddRef(EngineTexture*) {}
void textureReleaseRef(EngineTexture*& slot) { slot = nullptr; }
void textureDtor(EngineTexture*) {}
void pathStripExtension(std::string& out, const std::string& in) { out = in; }
QueueProfiler::QueueProfiler(const std::string& title) : name(title), id(0) {}
QueueProfiler::~QueueProfiler() {}
void QueueProfiler::begin() {}
void QueueProfiler::end() {}
}
namespace dx9rend {
int ShaderParameter::addRef() { return 1; }
int ShaderParameter::release() { return 0; }
}
namespace geom {
class LightManager;
LightManager* g_LightManager = nullptr;
}
namespace geom {
Terrain::Terrain() {}
Terrain::~Terrain() {}
}

bool equalsIgnoreCase(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return false;
    }
    return true;
}


// Terrain: the virtuals UndergrowthSystem asks about, over values from the level's terraindata.
namespace geom {
struct FakeTerrain : Terrain {
    int getPatchCount() override { return m_patchCount; }
    int getPatchSize() override { return m_patchSize; }
    const Vec3* getPrimaryWorldScale() override { return &m_worldScale; }
    float getPatchField9C(int) override { return 0.0f; }
    float getPatchField98(int) override { return 0.0f; }
    void* getPatchColormap(int) override { return &m_texture; }
    void* getPatchLightmap(int) override { return &m_texture; }
    bool getPatchHasNoDetail(int) override { return m_noDetail != 0; }
    int m_patchCount = 4;
    int m_patchSize = 128;
    int m_noDetail = 0;
    Vec3 m_worldScale;
    dx9rend::EngineTexture m_texture;
    void key() {}
};
}
}}

static world::Heightmap* tile(const std::string& dir, const std::string& name, int bits, int side,
                              float sxz, float sy, int px, int pz) {
    const std::vector<unsigned char> bytes = readWhole(dir + "/" + name);
    const size_t need = static_cast<size_t>(side) * side * bits / 8;
    if (bytes.size() < need) { std::fprintf(stderr, "undergrowth: %s is cut short\n", name.c_str()); std::exit(2); }
    world::Heightmap* map = new world::Heightmap();
    map->setSize(side, side);
    map->setPos(px, pz);
    Vec3 scale;
    scale.x = sxz; scale.y = sy; scale.z = sxz;
    map->setScale(scale);
    map->setBitResolution(bits);
    map->m_heightData = new unsigned char[need];
    std::memcpy(map->m_heightData, bytes.data(), need);
    return map;
}


namespace dice { namespace hfe {
IBase* objectManager = nullptr;
IBase* objectTemplateManager = nullptr;
namespace geom { IBase* g_GeometryTemplateManager = nullptr; }
}}
namespace renddx9abi {
bool engineFileExists(const std::string& path) { return dice::hfe::fileManager && dice::hfe::fileManager->fileExists(path); }
}

namespace {
using namespace dice::hfe;
struct VTable { void* slots[128]; };
struct FakeGeomTemplate {
    void** vt;
    VTable table;
    std::string name;
    void* instance;
};
struct FakeBounds { float min[3]; float max[3]; float originRadius; float radius; unsigned char dirty; };
struct FakeGeom {
    void** vt;
    VTable table;
    FakeGeomTemplate* tmpl;
    FakeBounds bounds;
    float radius;
};
struct FakeObjectTemplate { void** vt; VTable table; };
struct FakeManager { void** vt; VTable table; };
struct FakeObject {
    void** vt;
    unsigned char pad[0x70 - sizeof(void*)];
    void* geometry;
    Mat4 transform;
    bool isOvergrowth;
    VTable table;
};
static_assert(offsetof(FakeObject, geometry) == 0x70, "geometry at IObject +0x70");

std::map<std::string, FakeGeomTemplate*> g_template_by_name;
std::map<std::string, FakeObjectTemplate*> g_object_template_by_name;
std::map<unsigned int, world::IObject*> g_objects;
FakeManager g_object_manager;
FakeManager g_object_template_manager;
FakeManager g_geometry_template_manager;

FakeGeomTemplate* geomTemplate(const std::string& name) {
    auto it = g_template_by_name.find(name);
    if (it != g_template_by_name.end()) return it->second;
    FakeGeomTemplate* t = new FakeGeomTemplate();
    std::memset(&t->table, 0, sizeof(t->table));
    t->vt = t->table.slots;
    t->name = name;
    FakeGeom* g = new FakeGeom();
    std::memset(&g->table, 0, sizeof(g->table));
    g->vt = g->table.slots;
    g->tmpl = t;
    g->bounds.min[0] = -1.0f; g->bounds.min[1] = -1.0f; g->bounds.min[2] = -1.0f;
    g->bounds.max[0] = 1.0f; g->bounds.max[1] = 1.0f; g->bounds.max[2] = 1.0f;
    g->bounds.originRadius = 1.7320508f;
    g->bounds.radius = 1.7320508f;
    g->radius = 1.7320508f;
    t->instance = g;
    for (int i = 0; i < 128; ++i) {
        g->table.slots[i] = reinterpret_cast<void*>(+[](FakeGeom*) -> int { return 1; });
        t->table.slots[i] = reinterpret_cast<void*>(+[](FakeGeomTemplate*) -> int { return 1; });
    }
    g->table.slots[14] = reinterpret_cast<void*>(+[](FakeGeom* s) -> void* { return static_cast<void*>(s->tmpl); });
    g->table.slots[16] = reinterpret_cast<void*>(+[](FakeGeom* s) -> void* { return static_cast<void*>(&s->bounds); });
    g->table.slots[17] = reinterpret_cast<void*>(+[](FakeGeom* s) -> float { return s->radius; });
    t->table.slots[4] = reinterpret_cast<void*>(+[](FakeGeomTemplate*) -> unsigned int { return 1u; });
    t->table.slots[6] = reinterpret_cast<void*>(+[](FakeGeomTemplate* s) -> const std::string& { return s->name; });
    t->table.slots[9] = reinterpret_cast<void*>(+[](FakeGeomTemplate* s) -> void* { return s->instance; });
    t->table.slots[11] = reinterpret_cast<void*>(+[](FakeGeomTemplate*) -> bool { return true; });
    g_template_by_name[name] = t;
    return t;
}

FakeObjectTemplate* objectTemplate(const std::string& name) {
    auto it = g_object_template_by_name.find(name);
    if (it != g_object_template_by_name.end()) return it->second;
    FakeObjectTemplate* t = new FakeObjectTemplate();
    std::memset(&t->table, 0, sizeof(t->table));
    t->vt = t->table.slots;
    t->table.slots[27] = reinterpret_cast<void*>(+[](FakeObjectTemplate*) {});
    g_object_template_by_name[name] = t;
    return t;
}

world::IObjectTemplate* fakeObjectGetTemplate(FakeManager*, const std::string& name) {
    return reinterpret_cast<world::IObjectTemplate*>(objectTemplate(name));
}
geom::IGeometryTemplate* fakeGeomGetTemplate(FakeManager*, const renddx9abi::HostString& name) {
    return reinterpret_cast<geom::IGeometryTemplate*>(geomTemplate(name));
}
std::map<unsigned int, world::IObject*>& fakeGetObjects(FakeManager*) { return g_objects; }
bool fakeIsOvergrowth(FakeObject* o) { return o->isOvergrowth; }
const Mat4& fakeTransform(FakeObject* o) { return o->transform; }
bool fakeSetComponent(FakeObject*, unsigned int, IBase*) { return true; }

FakeObject* makeObject(const std::string& tmplName, const Vec3& pos, const Vec3& rot) {
    FakeObject* o = new FakeObject();
    std::memset(&o->table, 0, sizeof(o->table));
    o->vt = o->table.slots;
    o->table.slots[22] = reinterpret_cast<void*>(&fakeSetComponent);
    o->table.slots[33] = reinterpret_cast<void*>(&fakeTransform);
    o->table.slots[76] = reinterpret_cast<void*>(&fakeIsOvergrowth);
    o->geometry = geomTemplate(tmplName)->instance;
    o->isOvergrowth = true;
    Mat4 m;
    std::memset(&m, 0, sizeof(m));
    m.m[0] = m.m[5] = m.m[10] = m.m[15] = 1.0f;
    setRotationZXY(m, -rot.z, -rot.y, -rot.x);
    m.m[12] = pos.x; m.m[13] = pos.y; m.m[14] = pos.z; m.m[15] = 1.0f;
    o->transform = m;
    return o;
}

std::vector<FakeObject*> g_static_objects;
}

// Reuses resolvePath from the undergrowth oracle: normalized path relative to the map folder.
static std::string resolveOvergrowthPath(const std::string& name) {
    std::string s = name;
    for (char& c : s) if (c == '\\') c = '/';
    const std::string prefix = "levels/";
    if (s.compare(0, prefix.size(), prefix) == 0) {
        size_t a = s.find('/', prefix.size());
        if (a != std::string::npos) {
            size_t b = s.find('/', a + 1);
            if (b != std::string::npos) s = s.substr(b + 1);
        }
    }
    const size_t slash = s.find_last_of('/');
    std::string out = slash == std::string::npos ? "" : s.substr(0, slash + 1);
    std::string base = slash == std::string::npos ? s : s.substr(slash + 1);
    for (char& c : base) if (c >= 'A' && c <= 'Z') c += 32;
    return out + base;
}

static void applyCon(geom::OverGrowth* og, const std::string& text) {
    std::istringstream in(text);
    std::string line;
    struct T { std::string name, geometry; float density=0, normal=1, rotation=0, same=0, others=0, rsx=1, rsy=1; };
    std::vector<std::pair<std::string, unsigned int>> materials;
    std::map<std::string, std::vector<T>> types;
    std::string activeMat, activeType;
    auto lower = [](std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; };
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::vector<std::string> w;
        std::string x;
        while (ls >> x) w.push_back(x);
        if (w.empty()) continue;
        std::string k = lower(w[0]);
        if (k == "overgrowth.addmaterial" && w.size() >= 3) {
            bool dup = false;
            for (auto& m : materials) if (m.second == (unsigned)std::atoi(w[2].c_str())) dup = true;
            if (!dup) { materials.push_back({w[1], (unsigned)std::atoi(w[2].c_str())}); activeMat = w[1]; activeType.clear(); }
        } else if (k == "overgrowth.setactivematerial" && w.size() >= 2) {
            activeMat.clear(); activeType.clear();
            for (auto& m : materials) if (lower(m.first) == lower(w[1])) { activeMat = m.first; break; }
        } else if (k == "overgrowth.addtype" && w.size() >= 2 && !activeMat.empty()) {
            bool dup = false;
            for (auto& t : types[activeMat]) if (t.name == w[1]) dup = true;
            if (!dup) {
                T t; t.name = w[1]; t.geometry = w[1];
                types[activeMat].push_back(t);
                activeType.clear();
            }
        } else if (k == "overgrowth.setactivetype" && w.size() >= 2 && !activeMat.empty()) {
            activeType.clear();
            for (auto& t : types[activeMat]) if (t.name == w[1]) activeType = w[1];
        } else if (k == "overgrowth.viewdistance" && w.size() >= 2) og->setViewDistance(std::strtof(w[1].c_str(), nullptr));
        else if (k == "overgrowth.viewdistancescale" && w.size() >= 2) og->setViewDistanceScale(std::strtof(w[1].c_str(), nullptr));
        else if (k == "overgrowth.closedistpercentage" && w.size() >= 2) og->setCloseDistPercentage(std::strtof(w[1].c_str(), nullptr));
        else if (k == "overgrowth.closedistfade" && w.size() >= 2) og->setCloseDistFade(std::strtof(w[1].c_str(), nullptr));
        else if (k == "overgrowth.path" && w.size() >= 2) og->setPath(w[1]);
        else if (k.rfind("overgrowthtype.", 0) == 0 && w.size() >= 2 && !activeMat.empty()) {
            T* t = nullptr;
            for (auto& e : types[activeMat]) if (e.name == activeType) t = &e;
            if (!t) continue;
            float v = std::strtof(w[1].c_str(), nullptr);
            if (k == "overgrowthtype.geometry") t->geometry = w[1];
            else if (k == "overgrowthtype.density") t->density = v;
            else if (k == "overgrowthtype.normalscale") t->normal = v;
            else if (k == "overgrowthtype.rotationscale") t->rotation = v;
            else if (k == "overgrowthtype.minradiustosame") t->same = v;
            else if (k == "overgrowthtype.minradiustoothers") t->others = v;
            else if (k == "overgrowthtype.randomscale" && w.size() >= 3) { t->rsx = v; t->rsy = std::strtof(w[2].c_str(), nullptr); }
        }
    }
    for (auto& m : materials) {
        og->addMaterial(m.first, m.second);
        og->setActiveMaterial(m.first);
        for (auto& t : types[m.first]) {
            og->addType(t.name);
            og->setActiveType(t.name);
            og->setTypeGeometry(t.geometry);
            og->setTypeDensity(t.density);
            og->setTypeNormalScale(t.normal);
            og->setTypeRotationScale(t.rotation);
            og->setTypeMinRadiusToSame(t.same);
            og->setTypeMinRadiusToOthers(t.others);
            Vec2 rs; rs.x = t.rsx; rs.y = t.rsy;
            og->setTypeRandomScale(rs);
        }
    }
}

int main(int argc, char** argv) {
    if (argc != 5) { std::fprintf(stderr, "usage: overgrowth LEVEL_DIR STATIC_LIST CELLS_FILE OUT_BIN\n"); return 2; }
    const std::string dir = argv[1];

    extern void* const clusterVtable[] asm("_ZTVN4dice3hfe5world16HeightmapClusterE");
    void* memory = ::operator new(sizeof(world::HeightmapCluster));
    std::memset(memory, 0, sizeof(world::HeightmapCluster));
    *static_cast<void* const**>(memory) = clusterVtable + 2;
    world::HeightmapCluster* cluster = static_cast<world::HeightmapCluster*>(memory);
    cluster->setHeightmapSize(1024);
    cluster->setClusterSize(3);
    cluster->m_heightmaps = new world::IHeightmap*[9]();
    const char* names[3][3] = {{"l1u1", "u1", "r1u1"}, {"l1", nullptr, "r1"}, {"l1d1", "d1", "r1d1"}};
    for (int sz = -1; sz <= 1; ++sz)
        for (int sx = -1; sx <= 1; ++sx) {
            const char* nm = names[sz + 1][sx + 1];
            world::Heightmap* map = nm
                ? tile(dir, std::string("heightmapsecondary_") + nm + ".raw", 8, 257, 4.0f, 0.64f, sx * 1024, sz * 1024)
                : tile(dir, "heightmapprimary.raw", 16, 513, 2.0f, 0.0025f, 0, 0);
            cluster->m_heightmaps[cluster->getGridIndex(sx, sz)] = map;
            if (!sx && !sz) cluster->m_primaryHeightmap = map;
        }

    static char fakeTerrainStorage[sizeof(geom::FakeTerrain)] __attribute__((aligned(16)));
    geom::FakeTerrain* terrain = new (fakeTerrainStorage) geom::FakeTerrain();
    terrain->m_worldScale.x = 2.0f; terrain->m_worldScale.y = 0.0025f; terrain->m_worldScale.z = 2.0f;
    terrain->m_patchCount = 4; terrain->m_patchSize = 128;

    static FakeFileManager files;
    static FakeClassManager classes;
    classes.m_cluster = cluster;
    classes.m_terrain = terrain;
    dice::hfe::fileManager = &files;
    dice::hfe::classManager = &classes;
    dice::hfe::settings = nullptr;

    std::memset(&g_object_manager.table, 0, sizeof(g_object_manager.table));
    g_object_manager.vt = g_object_manager.table.slots;
    std::memset(&g_object_template_manager.table, 0, sizeof(g_object_template_manager.table));
    g_object_template_manager.vt = g_object_template_manager.table.slots;
    std::memset(&g_geometry_template_manager.table, 0, sizeof(g_geometry_template_manager.table));
    g_geometry_template_manager.vt = g_geometry_template_manager.table.slots;
    g_object_manager.table.slots[13] = reinterpret_cast<void*>(&fakeGetObjects);
    g_object_template_manager.table.slots[9] = reinterpret_cast<void*>(&fakeObjectGetTemplate);
    g_geometry_template_manager.table.slots[6] = reinterpret_cast<void*>(&fakeGeomGetTemplate);
    dice::hfe::objectManager = reinterpret_cast<IBase*>(&g_object_manager);
    dice::hfe::objectTemplateManager = reinterpret_cast<IBase*>(&g_object_template_manager);
    dice::hfe::geom::g_GeometryTemplateManager = reinterpret_cast<IBase*>(&g_geometry_template_manager);

    // Read the static overgrowth objects: one per line, template and place and rotation.
    {
        std::ifstream list(argv[2]);
        std::string line;
        unsigned int id = 1;
        while (std::getline(list, line)) {
            std::istringstream ls(line);
            std::string name;
            float x, y, z, yaw = 0, pitch = 0, roll = 0;
            if (!(ls >> name >> x >> y >> z >> yaw >> pitch >> roll)) continue;
            Vec3 pos, rot;
            pos.x = x; pos.y = y; pos.z = z;
            rot.x = yaw; rot.y = pitch; rot.z = roll;
            FakeObject* o = makeObject(name, pos, rot);
            g_static_objects.push_back(o);
            g_objects[id++] = reinterpret_cast<world::IObject*>(o);
        }
    }

    void* ogMemory = reinterpret_cast<void*>(::operator new(sizeof(geom::OverGrowth)));
    std::memset(ogMemory, 0, sizeof(geom::OverGrowth));
    geom::OverGrowth* og = new (ogMemory) geom::OverGrowth();

    const std::vector<unsigned char> conBytes = readWhole(dir + "/overgrowth/overgrowth.con");
    applyCon(og, std::string(conBytes.begin(), conBytes.end()));
    og->initialize();
    og->preLoadResources();

    std::ofstream out(argv[4], std::ios::binary);
    unsigned long long total = 0;
    std::vector<unsigned int> wanted;
    {
        std::ifstream cellsIn(argv[3]);
        std::string line;
        while (std::getline(cellsIn, line)) {
            if (line.empty()) continue;
            wanted.push_back(static_cast<unsigned int>(std::strtoul(line.c_str(), nullptr, 10)));
        }
    }
    const int countX = og->m_patchCountX;
    const int countZ = og->m_patchCountZ;
    for (unsigned int patchIndex : wanted) {
        if (patchIndex >= static_cast<unsigned int>(countX * countZ)) { std::fprintf(stderr, "patch %u out of range\n", patchIndex); return 2; }
        const int x = patchIndex % countX;
        const int z = patchIndex / countX;
        geom::OverGrowthPatch* patch = og->m_patches + x + countX * z;
        const unsigned int count = static_cast<unsigned int>(patch->instances.size());
        unsigned int header[3] = {patchIndex, (unsigned int)x, count};
        out.write(reinterpret_cast<const char*>(header), sizeof(header));
        std::printf("PATCH %u x=%d z=%d instances=%u\n", patchIndex, x, z, count);
        for (unsigned int k = 0; k < count; ++k) {
            const geom::OverGrowthInstance& inst = patch->instances[k];
            const geom::OverGrowthGeometryPair& pair = og->m_geometries[inst.geometryIndex];
            char name[32];
            std::memset(name, 0, sizeof(name));
            std::strncpy(name, pair.full.name.c_str(), 31);
            out.write(name, sizeof(name));
            out.write(reinterpret_cast<const char*>(inst.transform.m), 16 * sizeof(float));
            out.write(reinterpret_cast<const char*>(&inst.scale), sizeof(float));
            out.write(reinterpret_cast<const char*>(&inst.shadow), sizeof(float));
            unsigned char flags = inst.generated ? 1 : 0;
            out.write(reinterpret_cast<const char*>(&flags), 1);
            unsigned char zero[3] = {0, 0, 0};
            out.write(reinterpret_cast<const char*>(zero), 3);
            ++total;
        }
    }
    std::printf("TOTAL patches=%zu instances=%llu\n", wanted.size(), total);
    return 0;
}
