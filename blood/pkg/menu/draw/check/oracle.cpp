// D11 parity oracle: compiles the real MenuRend/FSQuadDrawer/OverlayTexture C++ and records the
// quads, vertices, pictures, parameters and state each scripted operation produces.
#include "stubs.h"
#include "qd_probe.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <list>
#include <map>
#include <new>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#define private public
#include "GeomMisc/MenuRend/MemeTexture.cpp"
#undef private
#define private public
#include "GeomMisc/FSQuadDrawer.cpp"
#undef private
#define private public
#include "GeomMisc/OverlayTexture.cpp"
#undef private

using namespace dice::hfe;
using namespace dice::hfe::geom;
using namespace dice::hfe::dx9rend;

static FILE* g_out = nullptr;

static uint32_t fbits(float f) { uint32_t b; std::memcpy(&b, &f, 4); return b; }
static float bitsf(uint32_t b) { float f; std::memcpy(&f, &b, 4); return f; }
static float fbitsTok(const std::string& t) { return bitsf(static_cast<uint32_t>(std::strtoul(t.c_str(), nullptr, 10))); }
static int parseI(const std::string& t) { return static_cast<int>(std::strtol(t.c_str(), nullptr, 10)); }
static uint32_t parseU(const std::string& t) { return static_cast<uint32_t>(std::strtoul(t.c_str(), nullptr, 10)); }

static void emitEventList() {
    for (const StubEvent& e : g_events) {
        std::fprintf(g_out, "EVENT %u %u %d %u", e.name, e.kind, e.ival, e.n);
        for (uint32_t i = 0; i < e.n; ++i) std::fprintf(g_out, " %u", fbits(e.vals[i]));
        std::fprintf(g_out, "\n");
    }
    stub_clear_events();
}

// x64 Quad layout from QuadDrawer.cpp's static_asserts: texture2 +0x20, corners +0x48, size 0xC8.
static void fillRequest(unsigned char* buf, const std::vector<std::string>& tok, size_t at, MemeTexture* tex2) {
    std::memset(buf, 0, 0xC8);
    int has_clip = parseI(tok[at]);
    float cx = fbitsTok(tok[at + 1]), cy = fbitsTok(tok[at + 2]);
    float cw = fbitsTok(tok[at + 3]), ch = fbitsTok(tok[at + 4]);
    if (has_clip) {
        float* clip = new float[4]; clip[0]=cx; clip[1]=cy; clip[2]=cw; clip[3]=ch;
        std::memcpy(buf + 0x00, &clip, sizeof clip);
    }
    // x64 QuadDrawRequest layout (QuadDrawer.cpp): clip ptr at +0, blend at +8, dwords at
    // +0x0C..+0x18, byte18 at +0x1C, texture2 at +0x20 and corners at +0x48.
    buf[0x08] = static_cast<unsigned char>(parseI(tok[at + 5]));
    uint32_t dw08 = parseU(tok[at + 6]), dw0c = parseU(tok[at + 7]);
    uint32_t dw10 = parseU(tok[at + 8]), dw14 = parseU(tok[at + 9]);
    std::memcpy(buf + 0x0C, &dw08, 4);
    std::memcpy(buf + 0x10, &dw0c, 4);
    std::memcpy(buf + 0x14, &dw10, 4);
    std::memcpy(buf + 0x18, &dw14, 4);
    buf[0x1C] = static_cast<unsigned char>(parseI(tok[at + 10]));
    std::memcpy(buf + 0x20, &tex2, sizeof tex2);
    for (int c = 0; c < 4; ++c) {
        for (int f = 0; f < 7; ++f) {
            float v = fbitsTok(tok[at + 11 + c * 7 + f]);
            std::memcpy(buf + 0x48 + c * 32 + f * 4, &v, 4);
        }
    }
}

static void printPendingQd(void* qd, uint32_t& reported) {
    QdState st; qd_get_state(qd, &st);
    if (st.vertex_count < reported) reported = 0;
    uint32_t i = reported;
    while (i < st.vertex_count) {
        float v[11]; qd_get_vertex(qd, i, v);
        std::fprintf(g_out, "PV %u", i);
        for (int k = 0; k < 11; ++k) std::fprintf(g_out, " %u", fbits(v[k]));
        std::fprintf(g_out, "\n");
        ++i;
    }
    reported = st.vertex_count;
}

static void dumpQd(void* qd, uint32_t& reported) {
    QdState st; qd_get_state(qd, &st);
    std::fprintf(g_out,
        "QDSTATE base=%u vcount=%u cached=%d %d %d %d blend=%u dw08=%u dw0c=%u dw10=%u dw14=%u b18=%u half=%u %u %u %u\n",
        st.base_pos, st.vertex_count, st.cached_present, st.cached_engine,
        st.cached2_present, st.cached2_engine, st.blend, st.dw08, st.dw0c, st.dw10, st.dw14,
        st.byte18, fbits(st.half_u1), fbits(st.half_u2), fbits(st.half_v1), fbits(st.half_v2));
    emitEventList();
    for (const StubQdBatch& b : g_qd_batches) {
        std::fprintf(g_out, "BATCH base=%u count=%u pass=%u\n", b.base, b.count, b.pass);
        for (uint32_t i = 0; i < b.count; ++i) {
            std::fprintf(g_out, "BV %u", i);
            for (int k = 0; k < 11; ++k) std::fprintf(g_out, " %u", fbits(b.verts[i * 11 + k]));
            std::fprintf(g_out, "\n");
        }
    }
    stub_clear_batches();
    printPendingQd(qd, reported);
}

static void dumpTexture(MemeTexture* t, int slot, bool full) {
    std::fprintf(g_out, "T slot=%d has=%d id=%d name=%s b66=%u uvc=%u uvhc=%u pw=%d ph=%d pagew=%d pageh=%d uo=%u vo=%u uvw=%u uvh=%u\n",
        slot, t->m_texture ? 1 : 0,
        t->m_texture ? stub_texture_id(t->m_texture) : 0,
        t->m_name.empty() ? "-" : t->m_name.c_str(),
        static_cast<unsigned>(t->m_byte66),
        fbits(t->m_uvWidthCopy), fbits(t->m_uvHeightCopy),
        t->m_pixelWidth, t->m_pixelHeight, t->m_pageWidth, t->m_pageHeight,
        fbits(t->m_uOffset), fbits(t->m_vOffset), fbits(t->m_uvWidth), fbits(t->m_uvHeight));
    if (!full) return;
    if (!t->m_texture) {
        std::fprintf(g_out, "PIX -\n");
    } else {
        EngineTexture* tex = static_cast<EngineTexture*>(t->m_texture);
        TextureLockRecord* rec = textureLock(tex, 0, 0x7FFFFFFF);
        unsigned int n = rec && rec->pBits ? rec->width * rec->height * 4u : 0;
        const unsigned char* p = rec && rec->pBits ? static_cast<const unsigned char*>(rec->pBits) : nullptr;
        std::fprintf(g_out, "PIX");
        if (!p) std::fprintf(g_out, " -");
        else for (unsigned int i = 0; i < n; ++i) std::fprintf(g_out, " %u", static_cast<unsigned>(p[i]));
        std::fprintf(g_out, "\n");
        if (rec) textureUnlock(tex, rec);
    }
    auto dumpBytes = [&](const char* label, const unsigned char* p, int n) {
        std::fprintf(g_out, "%s", label);
        if (!p) { std::fprintf(g_out, " -\n"); return; }
        for (int i = 0; i < n; ++i) std::fprintf(g_out, " %u", static_cast<unsigned>(p[i]));
        std::fprintf(g_out, "\n");
    };
    int n = t->m_pageWidth * t->m_pageHeight;
    dumpBytes("CAN", t->m_canvas, n);
    dumpBytes("SAV", t->m_savedAlpha, n);
}

static void dumpFs(FSQuadDrawer* fs) {
    const FSQuadDrawerSettings& s = fs->m_settings;
    std::fprintf(g_out, "FS vcursor=%u icursor=%u cache=%zu weights", fs->m_vertexCursor, fs->m_indexCursor, fs->m_dimensionCache.size());
    for (int i = 0; i < 18; ++i) std::fprintf(g_out, " %u", fbits(s.weights[i]));
    std::fprintf(g_out, " gate=%u blur=%u\n", fbits(s.highPassGate), fbits(s.blurStrength));
    emitEventList();
}

struct FsOpInfo { int kind; uint32_t pass, w, h, grid; int src, dst, back, push, cm; };
static void emitFsOps(const FsOpInfo& info) {
    for (const StubFsDraw& d : g_fs_draws) {
        std::fprintf(g_out, "FSOP kind=%d pass=%u w=%u h=%u grid=%u base=%u vc=%u si=%u pc=%u src=%d dst=%d back=%d push=%d cm=%d\n",
            info.kind, info.pass, info.w, info.h, info.grid, d.base, d.vertex_count, d.start_index,
            d.primitive_count, info.src, info.dst, info.back, info.push, info.cm);
        for (uint32_t i = 0; i < d.vertex_count; ++i) {
            std::fprintf(g_out, "FSV %u", i);
            for (int k = 0; k < 6; ++k) std::fprintf(g_out, " %u", fbits(d.verts[i * 6 + k]));
            std::fprintf(g_out, "\n");
        }
        for (size_t i = 0; i < d.indices.size(); ++i)
            std::fprintf(g_out, "FSI %zu %u\n", i, static_cast<unsigned>(d.indices[i]));
    }
    stub_clear_batches();
}

static uint32_t g_ov_draws = 0;
struct OvVertexStub { float x, y, z, w; uint32_t colour; float u, v; };
static void dumpOverlay(OverlayTexture* ov) {
    std::fprintf(g_out, "OV rect=%u %u %u %u alpha=%u unknown=%u tpresent=%d tid=%d tname=%s dirty=%d%d%d%d%d cached=%u %u %u %u draws=%u\n",
        fbits(ov->m_rectX), fbits(ov->m_rectY), fbits(ov->m_rectW), fbits(ov->m_rectH),
        fbits(ov->m_alpha), ov->m_unknown1C,
        ov->m_texture ? 1 : 0, ov->m_texture ? stub_texture_id(ov->m_texture) : 0,
        ov->m_textureName.empty() ? "-" : ov->m_textureName.c_str(),
        ov->m_alphaDirty ? 1 : 0, ov->m_sizeDirty ? 1 : 0, ov->m_positionDirty ? 1 : 0,
        ov->m_dirty57 ? 1 : 0, ov->m_textureDirty ? 1 : 0,
        ov->m_cachedX, ov->m_cachedY, ov->m_cachedW, ov->m_cachedH, g_ov_draws);
    emitEventList();
    size_t sz = 0;
    const unsigned char* data = stub_buffer_data(ov->m_vertexBuffer, &sz);
    OvVertexStub v[6];
    std::memset(v, 0, sizeof v);
    if (data && sz >= sizeof v) std::memcpy(v, data, sizeof v);
    for (int i = 0; i < 6; ++i) {
        std::fprintf(g_out, "OVV %d %u %u %u %u %u %u %u\n", i,
            fbits(v[i].x), fbits(v[i].y), fbits(v[i].z), fbits(v[i].w),
            v[i].colour, fbits(v[i].u), fbits(v[i].v));
    }
}

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: oracle <script> <out>\n"); return 2; }
    std::ifstream in(argv[1]);
    if (!in) { std::fprintf(stderr, "cannot read script\n"); return 2; }
    g_out = std::fopen(argv[2], "w");
    if (!g_out) { std::fprintf(stderr, "cannot write out\n"); return 2; }
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(line);
    }

    MemeTexture* texs[4];
    for (int i = 0; i < 4; ++i) {
        texs[i] = new MemeTexture();
        // The retail constructor leaves these fields indeterminate; the parity baseline starts them
        // at the Blood defaults so a create-only texture has defined UV and pixel dimensions.
        texs[i]->m_pixelWidth = 0; texs[i]->m_pixelHeight = 0;
        texs[i]->m_pageWidth = 0; texs[i]->m_pageHeight = 0;
        texs[i]->m_uOffset = 0.0f; texs[i]->m_vOffset = 0.0f;
        texs[i]->m_uvWidth = 0.0f; texs[i]->m_uvHeight = 0.0f;
        texs[i]->m_uvWidthCopy = 0.0f; texs[i]->m_uvHeightCopy = 0.0f;
    }
    void* qd = qd_create();
    initializeFSQuadDrawer();
    FSQuadDrawer* fs = g_FSQuadDrawer;
    OverlayTexture* ov = new OverlayTexture();
    uint32_t reported_pending = 0;
    int op_index = 0;

    for (const std::string& ln : lines) {
        std::vector<std::string> tok;
        { std::istringstream ss(ln); std::string t; while (ss >> t) tok.push_back(t); }
        if (tok.empty()) continue;
        const std::string& cmd = tok[0];
        if (cmd == "treg") {
            stub_register_loaded(tok[1], parseI(tok[2]), parseI(tok[3]));
            continue;
        }
        if (cmd == "atlas") {
            stub_register_atlas(tok[1], tok[2], parseI(tok[3]), parseI(tok[4]),
                fbitsTok(tok[5]), fbitsTok(tok[6]), fbitsTok(tok[7]), fbitsTok(tok[8]));
            continue;
        }
        std::fprintf(g_out, "# %d %s\n", op_index++, cmd.c_str());
        stub_clear_events();
        stub_clear_batches();

        if (cmd == "m_set") {
            int slot = parseI(tok[1]);
            texs[slot]->setTexture(tok[2].c_str(), tok[3] == "-" ? "" : tok[3].c_str(), 0);
            dumpTexture(texs[slot], slot, false);
        } else if (cmd == "m_create") {
            int slot = parseI(tok[1]);
            texs[slot]->createTexture(parseU(tok[2]), parseU(tok[3]), 0);
            dumpTexture(texs[slot], slot, true);
        } else if (cmd == "m_release") {
            int slot = parseI(tok[1]);
            texs[slot]->releaseTexture();
            dumpTexture(texs[slot], slot, false);
        } else if (cmd == "m_set66") {
            int slot = parseI(tok[1]);
            texs[slot]->setByte66(static_cast<unsigned char>(parseI(tok[2])));
            dumpTexture(texs[slot], slot, false);
        } else if (cmd == "m_lost") {
            int slot = parseI(tok[1]);
            texs[slot]->onDeviceLost();
            dumpTexture(texs[slot], slot, false);
        } else if (cmd == "m_reset") {
            int slot = parseI(tok[1]);
            texs[slot]->onDeviceReset();
            dumpTexture(texs[slot], slot, true);
        } else if (cmd == "m_begin") {
            int slot = parseI(tok[1]);
            texs[slot]->beginShape(static_cast<unsigned char>(parseI(tok[2])));
            dumpTexture(texs[slot], slot, true);
        } else if (cmd == "m_plot") {
            int slot = parseI(tok[1]);
            unsigned char color = static_cast<unsigned char>(parseI(tok[2]));
            int n = parseI(tok[3]);
            std::vector<float> pts(n);
            for (int i = 0; i < n; ++i) pts[i] = fbitsTok(tok[4 + i]);
            texs[slot]->plotOutline(pts.empty() ? nullptr : &pts[0],
                pts.empty() ? nullptr : &pts[0] + pts.size(), color);
            dumpTexture(texs[slot], slot, true);
        } else if (cmd == "m_fill") {
            int slot = parseI(tok[1]);
            texs[slot]->fillCanvas(static_cast<unsigned char>(parseI(tok[2])));
            dumpTexture(texs[slot], slot, true);
        } else if (cmd == "m_apply") {
            int slot = parseI(tok[1]);
            texs[slot]->applyCanvas(static_cast<short>(parseI(tok[2])));
            dumpTexture(texs[slot], slot, true);
        } else if (cmd == "m_draw_uv") {
            int slot = parseI(tok[1]);
            int s2 = parseI(tok[2]);
            unsigned char buf[0xC8];
            fillRequest(buf, tok, 3, s2 >= 0 ? texs[s2] : nullptr);
            size_t uv = 3 + 39;
            texs[slot]->drawUV(buf, fbitsTok(tok[uv]), fbitsTok(tok[uv + 1]),
                               fbitsTok(tok[uv + 2]), fbitsTok(tok[uv + 3]));
            dumpTexture(texs[slot], slot, false);
            dumpQd(qd, reported_pending);
        } else if (cmd == "m_draw_other") {
            int slot = parseI(tok[1]);
            int oth = parseI(tok[2]);
            int s2 = parseI(tok[3]);
            unsigned char buf[0xC8];
            fillRequest(buf, tok, 4, s2 >= 0 ? texs[s2] : nullptr);
            texs[slot]->drawOther(oth >= 0 ? texs[oth] : nullptr, buf);
            dumpTexture(texs[slot], slot, false);
            dumpQd(qd, reported_pending);
        } else if (cmd == "qd_submit") {
            int slot = parseI(tok[1]);
            int s2 = parseI(tok[2]);
            QdRequestFlat f;
            std::memset(&f, 0, sizeof f);
            size_t at = 3;
            f.has_clip = parseI(tok[at]);
            f.cx = fbitsTok(tok[at + 1]); f.cy = fbitsTok(tok[at + 2]);
            f.cw = fbitsTok(tok[at + 3]); f.ch = fbitsTok(tok[at + 4]);
            f.blend_byte = parseI(tok[at + 5]);
            f.dw08 = parseU(tok[at + 6]); f.dw0c = parseU(tok[at + 7]);
            f.dw10 = parseU(tok[at + 8]); f.dw14 = parseU(tok[at + 9]);
            f.byte18 = parseI(tok[at + 10]);
            for (int c = 0; c < 4; ++c)
                for (int k = 0; k < 7; ++k)
                    f.corners[c][k] = fbitsTok(tok[at + 11 + c * 7 + k]);
            size_t uv = at + 39;
            qd_submit_flat(qd, slot >= 0 ? texs[slot] : nullptr, s2 >= 0 ? texs[s2] : nullptr,
                &f, fbitsTok(tok[uv]), fbitsTok(tok[uv + 1]), fbitsTok(tok[uv + 2]), fbitsTok(tok[uv + 3]));
            dumpQd(qd, reported_pending);
        } else if (cmd == "qd_flush") {
            qd_flush(qd); dumpQd(qd, reported_pending);
        } else if (cmd == "qd_begin") {
            qd_begin_frame(qd); dumpQd(qd, reported_pending);
        } else if (cmd == "qd_end") {
            qd_end_frame(qd); dumpQd(qd, reported_pending);
        } else if (cmd == "qd_reset") {
            qd_reset_state(qd); dumpQd(qd, reported_pending);
        } else if (cmd == "qd_core") {
            qd_core_event(qd, parseI(tok[1]), parseU(tok[2]), static_cast<unsigned char>(parseI(tok[3])));
            dumpQd(qd, reported_pending);
        } else if (cmd == "qd_lost") {
            qd_on_lost(qd); dumpQd(qd, reported_pending);
        } else if (cmd == "qd_on_reset") {
            qd_on_reset(qd); dumpQd(qd, reported_pending);
        } else if (cmd == "fs_pass" || cmd == "fs_hemi" || cmd == "fs_tinnitus") {
            uint32_t pass = 0, grid = 0; int src, dst, push = 1;
            if (cmd == "fs_pass") {
                pass = parseU(tok[1]); grid = parseU(tok[2]); src = parseI(tok[3]); dst = parseI(tok[4]);
                push = parseI(tok[5]);
                fsQuadDrawerTexturePass(pass, static_cast<EngineTexture*>(texs[src]->m_texture),
                    static_cast<EngineTexture*>(texs[dst]->m_texture), push != 0, grid);
            } else if (cmd == "fs_hemi") {
                src = parseI(tok[1]); dst = parseI(tok[2]); pass = 17; grid = 0; push = 1;
                fsQuadDrawerDrawHemiMap(static_cast<EngineTexture*>(texs[src]->m_texture),
                    static_cast<EngineTexture*>(texs[dst]->m_texture));
            } else {
                src = parseI(tok[1]); dst = parseI(tok[2]); pass = 9; grid = 1; push = 1;
                fsQuadDrawerCaptureTinnitus(static_cast<EngineTexture*>(texs[src]->m_texture),
                    static_cast<EngineTexture*>(texs[dst]->m_texture));
            }
            FsOpInfo info{0, pass, static_cast<uint32_t>(texs[src]->m_pageWidth), static_cast<uint32_t>(texs[src]->m_pageHeight),
                grid, stub_texture_id(texs[src]->m_texture), stub_texture_id(texs[dst]->m_texture), 0, push, 0};
            dumpFs(fs); emitFsOps(info);
        } else if (cmd == "fs_source" || cmd == "fs_blit") {
            uint32_t pass = 0, grid = 0; int src, back = 1, push = 1, cm = 0;
            if (cmd == "fs_source") {
                pass = parseU(tok[1]); src = parseI(tok[2]); back = parseI(tok[3]);
                push = parseI(tok[4]); grid = parseU(tok[5]); cm = parseI(tok[6]) ? 1 : 0;
                fsQuadDrawerSourcePass(pass, static_cast<EngineTexture*>(texs[src]->m_texture),
                    back != 0, push != 0, grid, cm ? stub_custom_matrix_ptr() : nullptr);
            } else {
                src = parseI(tok[1]);
                fsQuadDrawerBlitToBackBuffer(static_cast<EngineTexture*>(texs[src]->m_texture));
            }
            FsOpInfo info{1, pass, static_cast<uint32_t>(texs[src]->m_pageWidth), static_cast<uint32_t>(texs[src]->m_pageHeight),
                grid, stub_texture_id(texs[src]->m_texture), -1, back, push, cm ? 777 : 0};
            dumpFs(fs); emitFsOps(info);
        } else if (cmd == "fs_quad" || cmd == "fs_viewport") {
            uint32_t w, h, grid;
            if (cmd == "fs_quad") {
                w = parseU(tok[1]); h = parseU(tok[2]); grid = parseU(tok[3]);
                fs->drawQuad(static_cast<unsigned short>(w), static_cast<unsigned short>(h), grid);
            } else {
                w = 640; h = 480; grid = parseU(tok[1]);
                fsQuadDrawerDrawCurrentEffect(grid);
            }
            FsOpInfo info{2, 0, w, h, grid, 0, -1, 0, 0, 0};
            dumpFs(fs); emitFsOps(info);
        } else if (cmd == "fs_settings") {
            FSQuadDrawerSettings s;
            for (int i = 0; i < 18; ++i) s.weights[i] = fbitsTok(tok[1 + i]);
            s.highPassGate = fbitsTok(tok[19]);
            s.blurStrength = fbitsTok(tok[20]);
            fsQuadDrawerSetSettings(s);
            dumpFs(fs);
        } else if (cmd == "fs_blur") {
            fsQuadDrawerSetBlurStrength(fbitsTok(tok[1]));
            dumpFs(fs);
        } else if (cmd == "fs_recip" || cmd == "fs_half") {
            EngineTexture tex;
            tex.width = parseU(tok[1]); tex.height = parseU(tok[2]);
            Vec2 v = cmd == "fs_recip" ? textureReciprocalSize(&tex) : textureHalfTexelSize(&tex);
            std::fprintf(g_out, "VEC %u %u\n", fbits(v.x), fbits(v.y));
        } else if (cmd == "ov_set_size") {
            Vec2 v; v.x = fbitsTok(tok[1]); v.y = fbitsTok(tok[2]);
            ov->setSize(v); dumpOverlay(ov);
        } else if (cmd == "ov_set_pos") {
            Vec2 v; v.x = fbitsTok(tok[1]); v.y = fbitsTok(tok[2]);
            ov->setPosition(v); dumpOverlay(ov);
        } else if (cmd == "ov_set_alpha") {
            ov->setAlpha(fbitsTok(tok[1])); dumpOverlay(ov);
        } else if (cmd == "ov_set_tex") {
            ov->setTexture(tok[1] == "-" ? "" : tok[1].c_str()); dumpOverlay(ov);
        } else if (cmd == "ov_set_word") {
            ov->setWord1C(parseU(tok[1])); dumpOverlay(ov);
        } else if (cmd == "ov_draw") {
            ov->draw(); g_ov_draws++; dumpOverlay(ov);
        } else if (cmd == "ov_reset") {
            ov->onDeviceReset(); dumpOverlay(ov);
        } else if (cmd == "ov_lost") {
            ov->onDeviceLost(); dumpOverlay(ov);
        } else if (cmd == "ov_destroy") {
            ov->onDeviceDestroy(); dumpOverlay(ov);
        } else {
            std::fprintf(stderr, "unknown command %s\n", cmd.c_str());
        }
    }
    std::fclose(g_out);
    return 0;
}
