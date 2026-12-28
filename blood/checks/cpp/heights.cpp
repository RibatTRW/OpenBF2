// The engine's own ground height, for the points parts/terrain.py gives it. Heightmap.cpp and
// HeightmapCluster.cpp are linked as they are; this file only fills the objects they work on.
// Built with -fno-access-control, and linked leaving out what these two calls never reach.
#include "Physics/Heightmap.h"
#include "Physics/HeightmapCluster.h"
#include "Game/Utility/Vars.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <new>
#include <string>
#include <vector>

using namespace dice::hfe;

// HeightmapCluster.cpp asks for a setting while the program starts; there is no settings store here,
// so each one is its default, kept where the returned pointer stays good.
int* dice::hfe::Vars::getInt(const char*, int fallback) { return new int(fallback); }
float* dice::hfe::Vars::getFloat(const char*, float fallback) { return new float(fallback); }

// The cluster's constructor registers with the event manager, which needs most of the game, so the
// object is made without it and given the shipped vtable for its virtual dispatch.
extern void* const clusterVtable[] asm("_ZTVN4dice3hfe5world16HeightmapClusterE");

static std::vector<unsigned char> readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) { std::fprintf(stderr, "heights: cannot read %s\n", path.c_str()); std::exit(2); }
    return std::vector<unsigned char>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

static world::Heightmap* tile(const std::string& path, int bits, int side, float sxz, float sy, int px, int pz) {
    std::vector<unsigned char> bytes = readFile(path);
    const size_t need = static_cast<size_t>(side) * side * bits / 8;
    if (bytes.size() < need) { std::fprintf(stderr, "heights: %s is cut short\n", path.c_str()); std::exit(2); }
    world::Heightmap* map = new world::Heightmap();
    map->setSize(side, side);
    map->setPos(px, pz);
    Vec3 scale;
    scale.x = sxz;
    scale.y = sy;
    scale.z = sxz;
    map->setScale(scale);
    map->setBitResolution(bits);
    map->m_heightData = new unsigned char[need];
    std::memcpy(map->m_heightData, bytes.data(), need);
    // loadHeightData caps 16-bit samples at 0xFF00 after reading through the file manager, which is not
    // here; a map that needed the cap would be read differently than the game reads it.
    if (bits == 16) {
        const unsigned short* s = static_cast<const unsigned short*>(map->m_heightData);
        for (size_t i = 0; i < need / 2; ++i)
            if (s[i] > 0xFF00u) { std::fprintf(stderr, "heights: %s holds a sample the loader would cap\n", path.c_str()); std::exit(2); }
    }
    return map;
}

int main(int argc, char** argv) {
    if (argc != 5) { std::fprintf(stderr, "usage: heights DATA POINTS OUT REPEAT\n"); return 2; }
    const std::string dir = argv[1];
    void* memory = ::operator new(sizeof(world::HeightmapCluster));
    std::memset(memory, 0, sizeof(world::HeightmapCluster));
    *static_cast<void* const**>(memory) = clusterVtable + 2;
    world::HeightmapCluster* cluster = static_cast<world::HeightmapCluster*>(memory);
    cluster->setHeightmapSize(1024);
    cluster->setClusterSize(3);

    const char* names[3][3] = {{"l1u1", "u1", "r1u1"}, {"l1", nullptr, "r1"}, {"l1d1", "d1", "r1d1"}};
    for (int sz = -1; sz <= 1; ++sz)
        for (int sx = -1; sx <= 1; ++sx) {
            const char* name = names[sz + 1][sx + 1];
            world::Heightmap* map = name
                ? tile(dir + "/heightmapsecondary_" + name + ".raw", 8, 257, 4.0f, 0.64f, sx * 1024, sz * 1024)
                : tile(dir + "/heightmapprimary.raw", 16, 513, 2.0f, 0.0025f, 0, 0);
            cluster->m_heightmaps[cluster->getGridIndex(sx, sz)] = map;
        }

    const std::vector<unsigned char> raw = readFile(argv[2]);
    const size_t count = raw.size() / 8;
    std::vector<float> points(count * 2), result(count);
    std::memcpy(points.data(), raw.data(), count * 8);
    const int repeat = std::atoi(argv[4]);
    const auto start = std::chrono::steady_clock::now();
    for (int r = 0; r < repeat; ++r)
        for (size_t i = 0; i < count; ++i)
            result[i] = cluster->getHeightInWorldCoords(points[2 * i], points[2 * i + 1]);
    const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count();
    std::ofstream(argv[3], std::ios::binary).write(reinterpret_cast<const char*>(result.data()), count * 4);
    std::printf("%zu %.3f\n", count, count && repeat ? double(ns) / double(count) / repeat : 0.0);
    return 0;
}
