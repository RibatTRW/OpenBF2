// Reference oracle copied from Code/BF2/Physics/Heightmap.cpp (client arm) and
// HeightmapCluster.cpp (client arm). It reads the gaza_2 raw heightmaps and writes
// 100,000 (x, z, expected) records for the Blood parity test. The dedicated-arm
// long-double formula is also evaluated only to measure and explain its difference.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>

struct Tile {
    int sizeX = 0, sizeZ = 0, halfX = 0, halfZ = 0;
    int posX = 0, posZ = 0;
    float scaleX = 0, scaleY = 0, scaleZ = 0;
    float invX = 0, invZ = 0;
    std::vector<uint16_t> h;
};

static int getHeightFromGrid(const Tile& t, int x, int z) {
    int index = t.halfX + x + (t.halfZ + z) * t.sizeX;
    return (int)t.h[(size_t)index];
}

// Client arm of Heightmap::getHeightInLocalCoords (DEDICATED=0): binary32.
static float heightLocal(float x, float z, const Tile& t) {
    const float gx = x * t.invX;
    const float gz = z * t.invZ;
    const int ix = (int)std::floor(gx);
    const int iz = (int)std::floor(gz);
    const float fx = gx - (float)ix;
    const float fz = gz - (float)iz;
    float base, blend;
    if (fx <= 0.0f) {
        base = (float)getHeightFromGrid(t, ix, iz);
        if (fz <= 0.0f) blend = 0.0f;
        else base = (float)getHeightFromGrid(t, ix, iz), blend = ((float)getHeightFromGrid(t, ix, iz + 1) - base) * fz;
    } else if (fz <= 0.0f) {
        base = (float)getHeightFromGrid(t, ix, iz);
        blend = ((float)getHeightFromGrid(t, ix + 1, iz) - base) * fx;
    } else {
        const float gxInv = 1.0f - fx;
        if (gxInv <= fz) {
            const float fzInv = 1.0f - fz;
            base = (float)getHeightFromGrid(t, ix + 1, iz + 1);
            blend = ((float)getHeightFromGrid(t, ix + 1, iz) - base) * fzInv
                  + ((float)getHeightFromGrid(t, ix, iz + 1) - base) * gxInv;
        } else {
            base = (float)getHeightFromGrid(t, ix, iz);
            blend = ((float)getHeightFromGrid(t, ix, iz + 1) - base) * fz
                  + ((float)getHeightFromGrid(t, ix + 1, iz) - base) * fx;
        }
    }
    return (blend + base) * t.scaleY;
}

// Linux dedicated arm (DEDICATED=1, x87 long double), narrowed to f32 only at the end.
static float heightLocalDedicatedNarrowed(float x, float z, const Tile& t) {
    using R = long double;
    const float gx = (float)((R)t.invX * (R)x);
    const float gz = (float)((R)t.invZ * (R)z);
    const int ix = (int)std::floor(gx);
    const int iz = (int)std::floor(gz);
    const float fx = (float)((R)gx - (R)ix);
    const float fz = (float)((R)gz - (R)iz);
    R base, blend;
    if (!(fx > 0.0f)) {
        base = (R)getHeightFromGrid(t, ix, iz);
        blend = (fz > 0.0f)
            ? (R)((R)fz * ((R)getHeightFromGrid(t, ix, iz + 1) - base))
            : (R)0.0L;
    } else if (!(fz > 0.0f)) {
        base = (R)getHeightFromGrid(t, ix, iz);
        blend = (R)fx * ((R)getHeightFromGrid(t, ix + 1, iz) - base);
    } else {
        const float inverseX = (float)((R)1 - (R)fx);
        if ((R)inverseX > (R)fz) {
            base = (R)getHeightFromGrid(t, ix, iz);
            const float first = (float)((R)fz * ((R)getHeightFromGrid(t, ix, iz + 1) - base));
            blend = (R)fx * ((R)getHeightFromGrid(t, ix + 1, iz) - base) + (R)first;
        } else {
            base = (R)getHeightFromGrid(t, ix + 1, iz + 1);
            const float inverseZ = (float)((R)1 - (R)fz);
            const float first = (float)((R)inverseZ * ((R)getHeightFromGrid(t, ix + 1, iz) - base));
            blend = (R)inverseX * ((R)getHeightFromGrid(t, ix, iz + 1) - base) + (R)first;
        }
    }
    const R sum = blend + base;
    const R height = sum * (R)t.scaleY;
    return (float)height;
}

static std::vector<uint8_t> readFile(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) { std::fprintf(stderr, "missing %s\n", path.c_str()); std::exit(2); }
    std::fseek(f, 0, SEEK_END);
    long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    std::vector<uint8_t> b((size_t)n);
    if (n && std::fread(b.data(), 1, (size_t)n, f) != (size_t)n) std::exit(2);
    std::fclose(f);
    return b;
}

static Tile loadTile(const std::string& path, int bits, int sx, int sz, float scx, float scy, float scz,
                     int posX, int posZ) {
    Tile t;
    t.sizeX = sx; t.sizeZ = sz; t.halfX = sx / 2; t.halfZ = sz / 2;
    t.posX = posX; t.posZ = posZ;
    t.scaleX = scx; t.scaleY = scy; t.scaleZ = scz;
    t.invX = 1.0f / scx; t.invZ = 1.0f / scz;
    auto bytes = readFile(path);
    size_t count = (size_t)sx * sz;
    t.h.resize(count);
    if (bits == 16) {
        if (bytes.size() < count * 2) { std::fprintf(stderr, "short %s\n", path.c_str()); std::exit(2); }
        for (size_t i = 0; i < count; ++i) {
            uint16_t v = (uint16_t)(bytes[2 * i] | (bytes[2 * i + 1] << 8));
            if (v > 0xFF00u) v = 0xFF00u;
            t.h[i] = v;
        }
    } else {
        if (bytes.size() < count) { std::fprintf(stderr, "short %s\n", path.c_str()); std::exit(2); }
        for (size_t i = 0; i < count; ++i) t.h[i] = bytes[i];
    }
    return t;
}

struct Cluster { Tile t[3][3]; float heightmapSize = 1024.0f; int clusterSize = 3; };

static bool isInside(const Cluster& c, float x, float z) {
    const float half = 0.5f * c.heightmapSize * std::fabs((float)c.clusterSize);
    if (half < std::fabs(x)) return false;
    if (half < std::fabs(z)) return false;
    return true;
}

static int sectorOf(float v, float half, float size) {
    int sector = 0;
    if (v >= 0.0f) { for (float p = v; p >= half; p -= size) ++sector; }
    else { for (float p = v; -half > p; p += size) --sector; }
    return sector;
}

static const Tile* tileAt(const Cluster& c, float x, float z) {
    const float half = 0.5f * c.heightmapSize;
    const float bound = std::fabs((float)c.clusterSize) * half;
    if (-bound >= x || x >= bound) return nullptr;
    if (-bound >= z || z >= bound) return nullptr;
    int sx = sectorOf(x, half, c.heightmapSize);
    int sz = sectorOf(z, half, c.heightmapSize);
    if (sx < -1 || sx > 1 || sz < -1 || sz > 1) return nullptr;
    return &c.t[sz + 1][sx + 1];
}

static float heightClient(const Cluster& c, float x, float z) {
    if (!isInside(c, x, z)) return 0.0f;
    const Tile* t = tileAt(c, x, z);
    if (!t) return 0.0f;
    return heightLocal(x - (float)t->posX, z - (float)t->posZ, *t);
}
static float heightDedicated(const Cluster& c, float x, float z) {
    if (!isInside(c, x, z)) return 0.0f;
    const Tile* t = tileAt(c, x, z);
    if (!t) return 0.0f;
    return heightLocalDedicatedNarrowed(x - (float)t->posX, z - (float)t->posZ, *t);
}

int main(int argc, char** argv) {
    if (argc != 3) { std::fprintf(stderr, "usage: oracle DATA_DIR OUT_BIN\n"); return 2; }
    std::string d = argv[1];
    Cluster c;
    c.t[1][1] = loadTile(d + "/heightmapprimary.raw", 16, 513, 513, 2.0f, 0.0025f, 2.0f, 0, 0);
    struct S { const char* n; int sx, sz; };
    S sec[8] = {
        {"l1u1", -1, -1}, {"u1", 0, -1}, {"r1u1", 1, -1},
        {"l1", -1, 0}, {"r1", 1, 0},
        {"l1d1", -1, 1}, {"d1", 0, 1}, {"r1d1", 1, 1},
    };
    for (auto& s : sec) {
        c.t[s.sz + 1][s.sx + 1] = loadTile(d + "/heightmapsecondary_" + s.n + ".raw",
                                           8, 257, 257, 4.0f, 0.64f, 4.0f, s.sx * 1024, s.sz * 1024);
    }

    std::vector<float> points;
    const float borders[7] = {-1536.0f, -1024.0f, -512.0f, 0.0f, 512.0f, 1024.0f, 1536.0f};
    const float offs[5] = {-0.5f, -0.0001f, 0.0f, 0.0001f, 0.5f};
    for (float bx : borders) for (float bz : borders) for (float ox : offs) for (float oz : offs) {
        points.push_back(bx + ox);
        points.push_back(bz + oz);
    }
    uint64_t st = 0x9E3779B97F4A7C15ULL;
    auto next = [&]() { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return st; };
    while (points.size() < 200000) {
        double u = (double)(next() >> 11) / (double)(1ULL << 53);
        double v = (double)(next() >> 11) / (double)(1ULL << 53);
        points.push_back((float)(u * 3072.0 - 1536.0));
        points.push_back((float)(v * 3072.0 - 1536.0));
    }
    size_t count = points.size() / 2;
    FILE* out = std::fopen(argv[2], "wb");
    if (!out) return 2;
    size_t dedicatedDiff = 0;
    for (size_t i = 0; i < count; ++i) {
        float x = points[2 * i], z = points[2 * i + 1];
        float hc = heightClient(c, x, z);
        float hd = heightDedicated(c, x, z);
        uint32_t bc, bd;
        std::memcpy(&bc, &hc, 4);
        std::memcpy(&bd, &hd, 4);
        if (bc != bd) ++dedicatedDiff;
        float rec[4];
        rec[0] = x; rec[1] = z;
        std::memcpy(&rec[2], &bc, 4);
        std::memcpy(&rec[3], &bd, 4);
        std::fwrite(rec, 4, 4, out);
    }
    std::fclose(out);
    std::printf("points=%zu dedicated_vs_client_f32_diff=%zu\n", count, dedicatedDiff);
    return 0;
}
