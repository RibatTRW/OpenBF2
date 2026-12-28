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
    if (std::ifstream(name, std::ios::binary).good()) return name;
    const size_t slash = name.find_last_of('/');
    std::string out = slash == std::string::npos ? name : name.substr(0, slash + 1);
    std::string base = slash == std::string::npos ? name : name.substr(slash + 1);
    for (char& c : base) if (c >= 'A' && c <= 'Z') c += 32;
    out += base;
    return out;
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

int main(int argc, char** argv) {
    if (argc != 4) { std::fprintf(stderr, "usage: undergrowth LEVEL_DIR CELLS_FILE OUT_BIN\n"); return 2; }
    const std::string dir = argv[1];
    const std::string levelPath = dir + "/";

    // The real HeightmapCluster over the map's nine raw height maps.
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
            const char* name = names[sz + 1][sx + 1];
            world::Heightmap* map = name
                ? tile(dir, std::string("heightmapsecondary_") + name + ".raw", 8, 257, 4.0f, 0.64f, sx * 1024, sz * 1024)
                : tile(dir, "heightmapprimary.raw", 16, 513, 2.0f, 0.0025f, 0, 0);
            cluster->m_heightmaps[cluster->getGridIndex(sx, sz)] = map;
            if (!sx && !sz) cluster->m_primaryHeightmap = map;
        }

    static char fakeTerrainStorage[sizeof(geom::FakeTerrain)] __attribute__((aligned(16)));
    geom::FakeTerrain* terrain = new (fakeTerrainStorage) geom::FakeTerrain();
    terrain->m_worldScale.x = 2.0f; terrain->m_worldScale.y = 0.0025f; terrain->m_worldScale.z = 2.0f;
    terrain->m_patchCount = 4; terrain->m_patchSize = 128;
    std::memset(&terrain->m_texture, 0, sizeof(terrain->m_texture));

    static FakeFileManager files;
    static FakeClassManager classes;
    classes.m_cluster = cluster;
    classes.m_terrain = terrain;
    dice::hfe::fileManager = &files;
    dice::hfe::classManager = &classes;
    dice::hfe::settings = nullptr;

    void* sysStorage = renddx9abi::engineAlloc(sizeof(geom::UndergrowthSystem));
    geom::UndergrowthSystem* system = new (sysStorage) geom::UndergrowthSystem();
    system->load(levelPath);
    if (!system->isLoaded()) { std::fprintf(stderr, "undergrowth: load failed\n"); return 2; }
    std::fprintf(stderr, "loaded: %u materials, %u cells per side, cell size %.4f, %u patch vertices, %u patch indices\n",
                 (unsigned)system->m_materials.size(), system->m_cellsPerSide, system->m_cellSize,
                 system->m_patchVertexCount, system->m_patchIndexCount);

    std::ifstream cellsIn(argv[2]);
    std::string line;
    std::vector<unsigned int> cells;
    while (std::getline(cellsIn, line)) {
        if (line.empty()) continue;
        cells.push_back(static_cast<unsigned int>(std::strtoul(line.c_str(), nullptr, 10)));
    }

    std::ofstream out(argv[3], std::ios::binary);
    unsigned long long totalV = 0, totalI = 0;
    for (unsigned int index : cells) {
        if (index >= system->m_cellCount) { std::fprintf(stderr, "cell %u out of range\n", index); return 2; }
        geom::UndergrowthCell* cell = &system->m_cells[index];
        geom::UndergrowthPatch* patch = &system->m_patches[0];
        patch->cell = cell;
        cell->patch = patch;
        patch->vertexCount = 0;
        patch->indexCount = 0;
        patch->built = 0;
        patch->primitiveCount = 0;
        patch->buildMaterial = 0;
        patch->buildType = 0;
        patch->buildRow = 0;
        patch->buildColumn = 0;
        system->buildPatch(cell, false);
        std::printf("CELL %u vertices=%u indices=%u\n", index, patch->vertexCount, patch->indexCount);
        const unsigned int header[3] = {index, patch->vertexCount, patch->indexCount};
        out.write(reinterpret_cast<const char*>(header), sizeof(header));
        if (patch->vertexCount)
            out.write(reinterpret_cast<const char*>(dx9rend::g_vertexBuffer.data()), patch->vertexCount * 16);
        if (patch->indexCount)
            out.write(reinterpret_cast<const char*>(dx9rend::g_indexBuffer.data()), patch->indexCount * 2);
        totalV += patch->vertexCount;
        totalI += patch->indexCount;
    }
    std::printf("TOTAL cells=%zu vertices=%llu indices=%llu\n", cells.size(), totalV, totalI);
    return 0;
}
