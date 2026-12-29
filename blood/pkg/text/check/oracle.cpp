// C++ reference oracle for BF-27 text-names parity check.
// Follows Code/BF2/GeomMisc/FontSystem/SwiffFont.cpp, FontSystem.cpp, GlyphPixelSnap.h,
// Code/BF2/Geom/NametagManager*, and Code/BF2/Geom/NameTagRenderer*.
#include "Code/BF2/GeomMisc/FontSystem/GlyphPixelSnap.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace dice::hfe::geom;

// ---- Part A: DifFont + SwiffFontObject + FontPorted ----

struct DifGlyph {
    uint16_t code;
    float bearingX, intField, rightBearing;
    uint16_t x, y, x2, y2;
    float bearingY, height;
};

struct GlyphCell {
    float cellLeft, right, left, top;
};

struct DifFont {
    uint32_t version = 0, atlasW = 0, atlasH = 0;
    std::string displayName;
    float size = 0.0f, scaleX = 1.0f, scaleY = 1.0f;
    float projection[16];
    std::map<uint16_t, DifGlyph> glyphs;
    std::map<uint32_t, float> kerns;

    DifFont() {
        for (int i = 0; i < 16; ++i) projection[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    }
    void setViewport(float w, float h) {
        if (w != 0.0f && h != 0.0f) {
            projection[0] = 2.0f / w;
            projection[5] = -2.0f / h;
            projection[12] = -1.0f;
            projection[13] = 1.0f;
        }
    }
    bool loadBytes(const std::string& data) {
        std::istringstream input(data);
        while (!input.eof()) {
            std::string word;
            input >> word;
            if (word.empty()) break;
            if (word == "header") {
                input >> version;
                char name[33] = {};
                input >> name[0];
                input.putback(name[0]);
                input.getline(name, 33);
                displayName += name;
                input >> atlasW;
                if (version > 1u) input >> atlasH; else atlasH = atlasW;
                input >> size;
            } else if (word == "glyphs") {
                uint32_t count = 0;
                input >> count;
                uint16_t code = 0;
                float left = 0, width = 0, right = 0;
                int top = 0;
                uint32_t x = 0, y = 0, x2 = 0, y2 = 0;
                for (; count && !input.eof(); --count) {
                    input >> code >> left >> width >> right >> top >> x >> y >> x2 >> y2;
                    DifGlyph g{};
                    g.code = code; g.bearingX = left; g.intField = width; g.rightBearing = right;
                    g.x = (uint16_t)x; g.y = (uint16_t)y; g.x2 = (uint16_t)x2; g.y2 = (uint16_t)y2;
                    g.bearingY = (float)top;
                    g.height = (float)((int)g.y2 - (int)g.y);
                    glyphs.insert(std::make_pair(code, g));
                }
            } else if (word == "kerning") {
                uint32_t count = 0;
                input >> count;
                uint16_t a = 0, b = 0;
                float amt = 0.0f;
                for (; count && !input.eof(); --count) {
                    input >> a >> b >> amt;
                    uint32_t key = (uint32_t)a | ((uint32_t)b << 16);
                    kerns.insert(std::make_pair(key, amt));
                }
            }
        }
        return true;
    }
    const DifGlyph* glyph(uint16_t ch) const {
        if (ch == 160) ch = 32;
        auto it = glyphs.find(ch);
        return it == glyphs.end() ? nullptr : &it->second;
    }
    float kerning(uint16_t a, uint16_t b) const {
        uint32_t key = (uint32_t)a | ((uint32_t)b << 16);
        auto it = kerns.find(key);
        return it == kerns.end() ? 0.0f : it->second;
    }
    void layout(const std::vector<uint16_t>& text, std::vector<GlyphCell>& out) const {
        out.resize(text.size());
        float pen = 0.0f;
        GlyphCell cell = {0.0f, 0.0f, 0.0f, 0.0f};
        for (size_t i = 0; i < text.size(); ++i) {
            uint16_t raw = text[i];
            const DifGlyph* g = glyph(raw);
            if (g) {
                float before = pen;
                if (i != 0) pen += kerning(text[i - 1], raw);
                float left = std::floor(g->bearingX + pen + 0.5f);
                float floorBefore = std::floor(before);
                cell.left = left;
                cell.cellLeft = (floorBefore >= left) ? left : floorBefore;
                float end = g->rightBearing + g->intField + left;
                cell.right = std::ceil(end);
                cell.top = std::floor(g->bearingY);
                pen = end;
            }
            out[i] = cell;
        }
    }
};

static void matMul(float* out, const float* a, const float* b) {
    float r[16];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            r[i * 4 + j] = a[i * 4 + 0] * b[0 * 4 + j] + a[i * 4 + 1] * b[1 * 4 + j]
                         + a[i * 4 + 2] * b[2 * 4 + j] + a[i * 4 + 3] * b[3 * 4 + j];
    std::memcpy(out, r, sizeof(r));
}

struct PortedGlyph { float u = 0, v = 0, width = 0; };
struct PortedFont {
    PortedGlyph glyphs[256];
    int height = 0, betweenWidth = 0, spaceWidth = 0, texW = 0, texH = 0;
    bool alphaTest = false, alphaBlend = false;
    std::string textureName;

    void loadBytes(const std::string& data) {
        const char* cur = data.data();
        const char* end = cur + data.size();
        while (cur < end) {
            const char* lineEnd = cur;
            while (lineEnd < end && *lineEnd != '\n' && *lineEnd != '\r') ++lineEnd;
            char line[256];
            unsigned len = (unsigned)(lineEnd - cur);
            if (len >= sizeof(line)) len = sizeof(line) - 1;
            std::memcpy(line, cur, len);
            line[len] = '\0';
            cur = lineEnd;
            while (cur < end && (*cur == '\n' || *cur == '\r')) ++cur;
            if (!len) continue;
            char nameBuf[128]; int val = 0;
            if (std::sscanf(line, "Texture = %127s", nameBuf) == 1) { textureName = nameBuf; continue; }
            if (std::sscanf(line, "TextureWidth = %d", &val) == 1) { texW = val; continue; }
            if (std::sscanf(line, "TextureHeight = %d", &val) == 1) { texH = val; continue; }
            if (std::sscanf(line, "BetweenWidth = %d", &val) == 1) { betweenWidth = val; continue; }
            if (std::sscanf(line, "SpaceWidth = %d", &val) == 1) { spaceWidth = val; continue; }
            if (std::sscanf(line, "Height = %d", &val) == 1) { height = val; continue; }
            if (std::sscanf(line, "AlphaTest = %d", &val) == 1) { alphaTest = val != 0; continue; }
            if (std::sscanf(line, "AlphaBlend = %d", &val) == 1) { alphaBlend = val != 0; continue; }
            char ch = 0; float left = 0, top = 0, right = 0;
            if (std::sscanf(line, "%c %f %f %f", &ch, &left, &top, &right) == 4) {
                unsigned char idx = (unsigned char)ch;
                if (texW > 0 && texH > 0) {
                    glyphs[idx].u = (0.5f / texW) + left * (1.0f / texW);
                    glyphs[idx].v = (0.5f / texH) + top * (1.0f / texH);
                }
                glyphs[idx].width = right - left + 1.0f;
            }
        }
    }
    int charWidth(unsigned char c) const { return c == ' ' ? spaceWidth : (int)glyphs[c].width + betweenWidth; }
    int textWidth(const std::string& s) const {
        int w = 0; for (unsigned char c : s) w += charWidth(c); return w;
    }
    int drawToTextureAdvance(int startX, const std::string& s) const {
        int px = startX;
        for (unsigned char c : s) px += (c == ' ' ? spaceWidth : (int)glyphs[c].width);
        return px;
    }
};

static uint32_t f32bits(float f) {
    if (f == 0.0f) f = 0.0f; // normalize -0.0
    uint32_t u = 0; std::memcpy(&u, &f, 4); return u;
}

// ---- Part B: NametagManager + NameTagRenderer oracle ----
struct V3 { float x, y, z; };
struct V4 { float x, y, z, w; };

static float ntClampF32(float v, float lo, float hi) {
    if (v >= hi) v = hi;
    if (!(v >= lo)) v = lo;
    return v;
}
static double ntClampF64(double v, double lo, double hi) {
    if (lo > v) return lo;
    if (hi < v) return hi;
    return v;
}
static int wrappedAbsDiff(int a, int b) {
    uint32_t d = (uint32_t)a - (uint32_t)b;
    uint32_t s = (d & 0x80000000u) ? 0xFFFFFFFFu : 0u;
    return (int)((d ^ s) - s);
}
static bool distanceChanged(int dist, int prev) {
    if (dist < 25 && dist != prev) return true;
    if (dist < 250 && wrappedAbsDiff(dist, prev) > 2) return true;
    if (dist < 400 && wrappedAbsDiff(dist, prev) > 5) return true;
    return wrappedAbsDiff(dist, prev) > 9;
}
static int normalize4(V4& v) {
    float lsq = v.x*v.x + v.y*v.y + v.z*v.z + v.w*v.w;
    if (std::fabs(lsq - 1.0f) < 1.1920929e-07f) return 0;
    if (std::fabs(lsq) < 1.42108547152020037174e-14f) { v = {0,0,0,0}; return -20001; }
    float s = 1.0f / std::sqrt(lsq);
    v.x *= s; v.y *= s; v.z *= s; v.w *= s;
    return 0;
}
static void projectOntoView(V4& pos, float vw, float vh) {
    float ihw = 1.0f / (vw * 0.5f);
    float ihh = 1.0f / (vh * 0.5f);
    float px = (float)(std::floor((double)((pos.x + 1.0f) / ihw)) - 0.5);
    float py = (float)(std::floor((double)((pos.y + 1.0f) / ihh)) - 0.5);
    pos.x = px * ihw - 1.0f;
    pos.y = py * ihh - 1.0f;
}
static double calcFog(const float fog[4], double d) {
    float ns = (float)(fog[0] * d);
    float nt = ns + fog[2];
    float ft = (float)(d * fog[1] + fog[3]);
    float fc = ft > fog[3] ? ft : fog[3];
    double vis = fc - std::pow((double)nt, 3.0);
    if (0.0 > vis) return 0.0;
    if (1.0 < vis) return 1.0;
    return vis;
}
static void fadeIn(double& st, double& val, double t0, double now, double delay, double dur) {
    double el = now - t0;
    bool grow;
    if (!(val <= 0.01)) grow = st > delay || val > 0.01;
    else if (!(st <= delay)) grow = true;
    else { st = el + st; grow = st > delay || val > 0.01; }
    if (grow) val = el / dur + val;
    if (0.0 > val) val = 0.0; else if (1.0 < val) val = 1.0;
}
static void fadeOut(double& st, double& val, double t0, double now, double dur) {
    val = val - (now - t0) / dur;
    st = 0.0;
    if (0.0 > val) val = 0.0; else if (1.0 < val) val = 1.0;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: oracle text <spec_file> | oracle names <spec_file>\n");
        return 2;
    }
    std::string mode = argv[1];
    std::ifstream in(argv[2]);
    if (!in) { std::fprintf(stderr, "cannot open %s\n", argv[2]); return 2; }

    if (mode == "text") {
        // Format:
        // PORTED <path> <text_hex_bytes>
        // DIF <path> <scale> <vw> <vh> <boxW> <align> <scrollIdx> <mx> <my> <u16_count> <u16...>
        std::map<std::string, DifFont> difCache;
        std::string cmd;
        while (in >> cmd) {
            if (cmd == "PORTED") {
                std::string path, hexText;
                in >> path >> hexText;
                std::ifstream f(path, std::ios::binary);
                std::string bytes((std::istreambuf_iterator<char>(f)), {});
                PortedFont pf;
                pf.loadBytes(bytes);
                std::string txt;
                if (hexText != "-") {
                    for (size_t i = 0; i + 1 < hexText.size(); i += 2) {
                        unsigned v = std::stoul(hexText.substr(i, 2), nullptr, 16);
                        txt.push_back((char)v);
                    }
                }
                int tw = pf.textWidth(txt);
                int adv = pf.drawToTextureAdvance(16, txt);
                std::printf("P %d %d %d %d\n", pf.height, pf.spaceWidth, tw, adv);
            } else if (cmd == "DIF") {
                std::string path;
                float scale, vw, vh, boxW, mx, my;
                int align, scrollIdx;
                size_t n;
                in >> path >> scale >> vw >> vh >> boxW >> align >> scrollIdx >> mx >> my >> n;
                std::vector<uint16_t> units(n);
                for (size_t i = 0; i < n; ++i) in >> units[i];
                auto it = difCache.find(path);
                if (it == difCache.end()) {
                    std::ifstream f(path, std::ios::binary);
                    std::string bytes((std::istreambuf_iterator<char>(f)), {});
                    DifFont df;
                    df.loadBytes(bytes);
                    it = difCache.emplace(path, std::move(df)).first;
                }
                DifFont& df = it->second;
                df.setViewport(vw, vh);
                df.scaleX = scale; df.scaleY = scale;
                std::vector<GlyphCell> cells;
                df.layout(units, cells);
                float measureW = 0.0f, measureH = 0.0f;
                if (!units.empty()) {
                    measureW = df.scaleX * cells.back().right;
                    measureH = cells.back().top * df.scaleY;
                }
                float alignOff = 0.0f;
                if (align == 1) alignOff = boxW - measureW;
                else if (align == 2) alignOff = (boxW - measureW) * 0.5f;

                uint32_t firstVis = 0, visCount = 0;
                float scrollOff = 0.0f;
                uint32_t len = (uint32_t)units.size();
                uint32_t sIdx = (uint32_t)scrollIdx;
                if (len > 0) {
                    if (sIdx > len) sIdx = len;
                    if (firstVis > sIdx) firstVis = sIdx;
                    if (firstVis >= len) firstVis = len - 1;
                    float boxU = std::floor(boxW / df.scaleX + 0.5f);
                    while (sIdx > firstVis && cells[sIdx - 1].right - cells[firstVis].left > boxU) ++firstVis;
                    while (firstVis + visCount < len && cells[firstVis + visCount].right - cells[firstVis].left <= boxU) ++visCount;
                    scrollOff = -(df.scaleX * cells[firstVis].left);
                }

                // Compute drawRun quads
                float t[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, mx,my,0,1};
                float off = alignOff + scrollOff;
                t[12] = (float)std::floor((double)(mx + off) + 0.5);
                t[13] = std::floor(my);
                float tmp[16], scaling[16] = {}, fm[16];
                matMul(tmp, t, df.projection);
                scaling[0] = df.scaleX; scaling[5] = df.scaleY; scaling[10] = 1.0f; scaling[15] = 1.0f;
                matMul(fm, scaling, tmp);
                float invW = 1.0f / (float)(df.atlasW ? df.atlasW : 1u);
                float invH = 1.0f / (float)(df.atlasH ? df.atlasH : 1u);
                float bias = (df.scaleX == 1.0f) ? 0.0099999998f : 0.0f;
                bool snapX = df.scaleX != 1.0f, snapY = df.scaleY != 1.0f;
                uint32_t qCount = visCount > 0 ? visCount : len;
                uint32_t qEnd = firstVis + qCount;
                uint32_t drawn = 0;
                uint64_t hash = 1469598103934665603ULL;
                auto mix = [&](uint32_t v) { hash ^= v; hash *= 1099511628211ULL; };
                for (size_t i = 0; i < cells.size(); ++i) {
                    mix(f32bits(cells[i].cellLeft));
                    mix(f32bits(cells[i].right));
                    mix(f32bits(cells[i].left));
                    mix(f32bits(cells[i].top));
                }
                for (uint32_t i = firstVis; i < qEnd && i < len; ++i) {
                    uint16_t ch = units[i] == 160 ? 32 : units[i];
                    const DifGlyph* g = df.glyph(ch);
                    if (!g) continue;
                    ++drawn;
                    float u1 = ((float)g->x + bias) * invW;
                    float v1 = ((float)g->y + bias) * invH;
                    float u2 = ((float)g->x2 + bias) * invW;
                    float v2 = ((float)g->y2 + bias) * invH;
                    float gh = (float)((int)g->y2 - (int)g->y);
                    float left = snapX ? glyphsnap::quadEdge(glyphsnap::roundPixel((double)cells[i].left * df.scaleX), df.scaleX) : cells[i].left - 0.5f;
                    float top = snapY ? glyphsnap::quadEdge(glyphsnap::roundPixel((double)cells[i].top * df.scaleY), df.scaleY) : cells[i].top - 0.5f;
                    float right = left + (float)((int)g->x2 - (int)g->x);
                    float bottom = top + gh;
                    float tlx = left * fm[0] + top * fm[4] + fm[8] * 0.5f + fm[12];
                    float tly = left * fm[1] + top * fm[5] + fm[9] * 0.5f + fm[13];
                    float brx = right * fm[0] + bottom * fm[4] + fm[8] * 0.5f + fm[12];
                    float bry = right * fm[1] + bottom * fm[5] + fm[9] * 0.5f + fm[13];
                    mix(f32bits(tlx)); mix(f32bits(tly)); mix(f32bits(brx)); mix(f32bits(bry));
                    mix(f32bits(u1)); mix(f32bits(v1)); mix(f32bits(u2)); mix(f32bits(v2));
                }
                std::printf("D %zu %u %u %u %08x %08x %016llx\n",
                    cells.size(), firstVis, visCount, drawn,
                    f32bits(alignOff), f32bits(scrollOff), (unsigned long long)hash);
            }
        }
        return 0;
    }

    if (mode == "names") {
        // 20 recorded moments
        int numMoments = 0;
        in >> numMoments;
        double mTime = 0.0;
        for (int mi = 0; mi < numMoments; ++mi) {
            double dt;
            float vw, vh, circleR;
            float cam[16], invV[16], proj[16], fog[4];
            int localTeam, localSquad, localCmd, localFP, viewerTeam, viewerKit, viewerOverhead, demo;
            float lvx, lvy, lvz;
            int nItems;
            in >> dt >> vw >> vh >> circleR;
            for (int i = 0; i < 16; ++i) in >> cam[i];
            for (int i = 0; i < 16; ++i) in >> invV[i];
            for (int i = 0; i < 16; ++i) in >> proj[i];
            for (int i = 0; i < 4; ++i) in >> fog[i];
            in >> localTeam >> localSquad >> localCmd >> localFP >> viewerTeam >> viewerKit >> viewerOverhead >> demo;
            in >> lvx >> lvy >> lvz >> nItems;

            mTime = dt + mTime;
            float phase = (float)(mTime * (double)6.28318548f);
            float pulse = (float)(0.5 - std::cos(std::fmod((double)phase, 6.2831854820251465)) * 0.5);
            std::printf("M %d %08x\n", mi, f32bits(pulse));

            for (int ii = 0; ii < nItems; ++ii) {
                int kind, slot, team, squad, isSL, isCmd, rank, kit, isSoldier, pose, vehType, vehCat, useP, manDown, primary, others, sameVeh, isLocal, inFrustum, isTarget, inCone, losClear, isUav;
                uint32_t flags;
                float px, py, pz, offX, offY, offZ, vRad, fx, fy, fz, health, armor;
                int ammoStat, isVehPco, hasArmor, textAdv;
                std::string pname;
                in >> kind >> slot >> pname >> team >> squad >> isSL >> isCmd >> rank >> kit >> isSoldier >> pose
                   >> vehType >> vehCat >> useP >> manDown >> primary >> others >> sameVeh >> isLocal
                   >> inFrustum >> isTarget >> inCone >> losClear >> isUav >> flags
                   >> px >> py >> pz >> offX >> offY >> offZ >> vRad >> fx >> fy >> fz
                   >> health >> armor >> ammoStat >> isVehPco >> hasArmor >> textAdv;

                V3 worldPos = {px, py, pz};
                int dist = 0;
                int heightDelta = 0, elevIcon = -1;
                float iconRot = 0.0f;
                int icon = -1, rankIcon = -1, colorIdx = -1;
                double fadeVal = 0.0, sightTime = 0.0, viewDist = (kind == 0 ? 120.0 : 1200.0);

                if (kind == 0) {
                    // Player
                    float dx = cam[12] - px, dz = cam[14] - pz;
                    dist = (int)std::sqrt(dz*dz + dx*dx);
                    float fdot = fz * cam[10] + fx * cam[8];
                    double ang = std::acos((double)ntClampF32(fdot, -1.0f, 1.0f));
                    float rdot = cam[0] * fx + cam[2] * fz;
                    iconRot = (rdot > 0.0f) ? (float)(6.28318548 - ang) : (float)ang;

                    V3 off = {0, 0, 0};
                    if (isSoldier) {
                        off = {0, 2.0f, 0};
                        if (pose == 1) { off.x *= 0.6f; off.y *= 0.6f; off.z *= 0.6f; }
                        else if (pose == 2) { off = {0, 0, 0}; }
                        else if (pose == 3) { off.x *= 0.7f; off.y *= 0.7f; off.z *= 0.7f; }
                    } else {
                        off.y = vRad * 0.35f + 0.45f;
                    }
                    worldPos = { (off.x + offX) + px, (off.y + offY) + py, (off.z + offZ) + pz };
                } else {
                    worldPos = { px + offX, py + offY, pz + offZ };
                    if (flags & 0x40000u) {
                        heightDelta = (int)(worldPos.y - lvy + 0.5f);
                        elevIcon = (heightDelta > 2) ? 0x30 : (heightDelta >= -2 ? -1 : 0x31);
                    }
                    float dx = lvx - worldPos.x, dz = lvz - worldPos.z;
                    int d0 = (int)std::sqrt(dz*dz + dx*dx);
                    dist = (int)((float)d0 + 0.5f);
                }

                if (kind != 0 || primary) flags |= 0x10000u; else flags &= ~0x10000u;
                bool active = true;
                if (kind == 0 && !(flags & 0x10000u)) active = false;
                if (active && !(flags & 0x20u) && !inFrustum) active = false;

                V4 trans = {0, 0, -1, 0};
                bool arrow = false;
                std::string label;
                if (active) {
                    if (kind == 0) {
                        bool hasBody = true;
                        if (team != viewerTeam && manDown) hasBody = false;
                        if (viewerOverhead) {
                            if ((flags & 0x400u) && viewerTeam != team) fadeOut(sightTime, fadeVal, 0.0, mTime, 1.0);
                            else fadeIn(sightTime, fadeVal, 0.0, mTime, 0.0, 0.7);
                        } else if (!hasBody) {
                            fadeOut(sightTime, fadeVal, 0.0, mTime, 0.6);
                        } else if (viewerKit == 5 && manDown) {
                            fadeOut(sightTime, fadeVal, 0.0, mTime, 14.0);
                        } else if (manDown) {
                            fadeOut(sightTime, fadeVal, 0.0, mTime, 0.6);
                        } else if ((flags & 0x400u) && viewerTeam != team && !demo) {
                            viewDist = 300.0;
                            bool inSight = (double)dist < 300.0 && (isTarget || (inCone && losClear));
                            if (inSight) {
                                double sh = (double)dist / viewDist;
                                fadeIn(sightTime, fadeVal, 0.0, mTime, 1.0 * sh, 1.0 * sh);
                            } else {
                                fadeOut(sightTime, fadeVal, 0.0, mTime, 1.0);
                            }
                            double sd = (double)dist * 1.0526315789473684;
                            double fo = ntClampF64(1.0 - (sd - viewDist * 0.66666666666666663) / (viewDist * 0.33333333333333331), 0.0, 1.0);
                            fadeVal = ntClampF64(fadeVal, 0.0, calcFog(fog, sd) * fo);
                        } else {
                            viewDist = 120.0;
                            bool inSight = isTarget || (inCone && losClear);
                            if (inSight) {
                                viewDist = 500.0;
                                fadeIn(sightTime, fadeVal, 0.0, mTime, 0.0, 0.7);
                                fadeVal = ntClampF64(1.0 - ((double)dist - 500.0 * 0.66666666666666663) / (500.0 * 0.33333333333333331), 0.0, 1.0) * fadeVal;
                            } else {
                                fadeOut(sightTime, fadeVal, 0.0, mTime, 1.5);
                                if ((double)dist < 120.0) {
                                    double fv = ntClampF64(1.0 - ((double)dist - 120.0 * 0.66666666666666663) / (120.0 * 0.33333333333333331), 0.0, 1.0);
                                    if (!(fv < fadeVal)) fadeVal = fv;
                                }
                            }
                        }

                        // refreshPlayerItem
                        rankIcon = !isLocal ? (rank + 1) : -1;
                        flags &= 0xFFFFA7DFu;
                        if (isSL) { icon = squad + 0x69; flags = (flags & ~0x200u) | 0x4000u; }
                        else if (isCmd) { icon = 0x69; flags &= ~0x200u; }
                        else {
                            flags &= ~0x20000u;
                            if (isSoldier) { icon = 0x5A; flags |= 0x200u; }
                            else {
                                int ic = 0x5A;
                                switch (vehType) {
                                    case 0: case 1: ic = 0x5F; break;
                                    case 2: ic = 0x51; break;
                                    case 3: case 15: case 17: case 18: ic = 0x5D; break;
                                    case 4: ic = 0x5C; break;
                                    case 5: case 6: case 7: case 16: ic = 0x61; break;
                                    case 8: ic = 0x64; break;
                                    case 9: ic = 0x65; break;
                                    case 10: case 11: case 12: case 13: case 21: ic = 0x60; break;
                                    case 14: case 24: case 25: ic = 0x5A; break;
                                    case 19: ic = 0x66; break;
                                    case 20: ic = 0x5E; break;
                                    case 22: ic = 0x62; break;
                                    case 23: ic = 0x63; break;
                                    default:
                                        if (!useP) {
                                            if (vehCat == 0) ic = 0x5B;
                                            else if (vehCat == 1) ic = 0x60;
                                            else if (vehCat == 2) ic = 0x61;
                                            else if (vehCat == 3) ic = 0x62;
                                        }
                                        break;
                                }
                                icon = ic; flags |= 0x200u;
                            }
                        }
                        if (localTeam == team) {
                            if (localCmd && isSL) colorIdx = 3;
                            else if (isCmd) { colorIdx = 2; flags &= ~0x20u; }
                            else if (squad != 0 && squad == localSquad) {
                                colorIdx = 3;
                                if (isLocal) flags &= ~0x20u; else flags |= 0x20u;
                            } else colorIdx = 2;
                        } else colorIdx = demo ? team : 1;
                        if (sameVeh) flags &= ~0x20u;
                        if (localFP && sameVeh) flags &= ~1u; else flags |= 1u;
                        if (localTeam == team) flags |= 0x10u; else flags &= ~0x10u;
                    } else {
                        bool shown = true;
                        if ((flags & 0x400u) && localTeam != team) shown = false;
                        if (shown) {
                            double range = viewDist > 0.0 ? viewDist : 9999.0;
                            double val = 1.0 - (double)dist / range;
                            fadeVal = (0.0 > val) ? 0.0 : (1.0 < val ? 1.0 : val);
                        } else fadeVal = 0.0;
                        colorIdx = (kind == 1) ? 0 : 2;
                    }

                    if (fadeVal > 0.01 && (flags & 1u)) {
                        float cx = cam[12] - worldPos.x, cy = cam[13] - worldPos.y, cz = cam[14] - worldPos.z;
                        float dw = std::sqrt(cz*cz + cy*cy + cx*cx);
                        float vz = worldPos.y * invV[6] + worldPos.z * invV[10] + worldPos.x * invV[2] + invV[14];
                        float vy = worldPos.y * invV[5] + worldPos.z * invV[9] + worldPos.x * invV[1] + invV[13];
                        float vx = worldPos.y * invV[4] + worldPos.z * invV[8] + worldPos.x * invV[0] + invV[12];
                        float ptx = vx, pty = vy;
                        arrow = ((flags & 0x20u) != 0) && !(vz > 1.0f);
                        if (!arrow) {
                            float cz2 = vy * proj[6] + vz * proj[10] + vx * proj[2] + proj[14];
                            float cy2 = vy * proj[5] + vz * proj[9] + vx * proj[1] + proj[13];
                            float cx2 = vy * proj[4] + vz * proj[8] + vx * proj[0] + proj[12];
                            ptx = cx2; pty = cy2;
                            float invz = 1.0f / cz2;
                            trans = {cx2 * invz, cy2 * invz, 1.0f, dw};
                            if (flags & 0x20u) {
                                float nr = -circleR;
                                arrow = !(trans.x >= nr) || !(trans.x <= circleR) || !(trans.y >= nr) || !(trans.y <= circleR);
                            }
                            if (!arrow) projectOntoView(trans, vw, vh);
                        }
                        if (arrow) {
                            trans = {
                                pty * proj[4] + ptx * proj[0] + proj[8] * 10.0f + proj[12],
                                pty * proj[5] + ptx * proj[1] + proj[9] * 10.0f + proj[13],
                                0.0f, 0.0f
                            };
                            normalize4(trans);
                            trans.x *= circleR; trans.y *= circleR; trans.z *= circleR; trans.w = 1.0f;
                            projectOntoView(trans, vw, vh);
                        }
                    }

                    if (fadeVal > 0.01) {
                        char buf[256];
                        if (kind == 0) {
                            std::string pass;
                            if (others != 0) { std::snprintf(buf, sizeof(buf), "  [+%d]", others); pass = buf; }
                            if (arrow && (flags & 8u)) { std::snprintf(buf, sizeof(buf), "[%dm]", dist); label = buf; }
                            else if ((flags & 8u) && (double)dist <= 300.0) {
                                std::snprintf(buf, sizeof(buf), "[%dm]  %s", dist, pname.c_str());
                                label = std::string(buf) + pass;
                            } else label = pname + pass;
                        } else if (kind == 1) {
                            if (!demo) { std::snprintf(buf, sizeof(buf), "[%dm]", dist); label = buf; }
                        } else {
                            if (!demo) {
                                if (isUav) label = pname;
                                else if (!arrow && (flags & 4u)) { std::snprintf(buf, sizeof(buf), "%s   [%im]", pname.c_str(), dist); label = buf; }
                                else { std::snprintf(buf, sizeof(buf), "[%im]", dist); label = buf; }
                            }
                        }
                    }
                }
                // Also compute bufferItem quad left/right
                int iconW = (((flags >> 1) & 1u) && rankIcon > 1) ? 16 : 0;
                int penX = iconW + ((!arrow || ((flags >> 3) & 1u)) ? textAdv : 0);
                float ihw = 1.0f / (vw * 0.5f);
                float halfPen = (float)penX * 0.5f;
                float pb = (halfPen - (float)std::floor((double)halfPen)) * ihw;
                float qLeft = -(halfPen * ihw) - pb;
                float qRight = (halfPen * ihw) - pb;

                std::printf("I %d %d %d %d %d %d %u %d %08x %08x %08x %08x %08x %08x %08x %s\n",
                    slot, dist, elevIcon, icon, rankIcon, colorIdx, flags, (int)arrow,
                    f32bits((float)fadeVal), f32bits(iconRot),
                    f32bits(trans.x), f32bits(trans.y), f32bits(trans.z),
                    f32bits(qLeft), f32bits(qRight),
                    label.empty() ? "-" : label.c_str());
            }
        }
        return 0;
    }
    return 2;
}
