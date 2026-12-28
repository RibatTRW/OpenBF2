// Compiles the real QuadDrawer.cpp with private access for the D11 oracle probe.
#include "stubs.h"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <list>
#include <map>
#include <new>
#include <set>
#include <sstream>
#include <stddef.h>
#include <string.h>
#include <string>
#include <utility>
#include <vector>

#define private public
#include "GeomMisc/MenuRend/QuadDrawer.cpp"
#undef private

#include "qd_probe.h"

using dice::hfe::IBase;
using dice::hfe::geom::QuadDrawer;
using dice::hfe::geom::QuadDrawRequest;
using dice::hfe::geom::QuadVertex;

void* qd_create() {
    IBase* d = dice::hfe::geom::createQuadDrawer(81031u, nullptr);
    dice::hfe::geom::g_QuadDrawer = d;
    return d;
}
void qd_submit_flat(void* drawer, void* tex, void* tex2, const QdRequestFlat* in,
                    float u0, float v0, float u1, float v1) {
    QuadDrawRequest req;
    std::memset(&req, 0, sizeof req);
    float clip[4] = {in->cx, in->cy, in->cw, in->ch};
    req.clipRect = in->has_clip ? clip : nullptr;
    req.blendByte = static_cast<unsigned char>(in->blend_byte);
    req.stateDw08 = in->dw08;
    req.stateDw0C = in->dw0c;
    req.stateDw10 = in->dw10;
    req.stateDw14 = in->dw14;
    req.stateByte18 = static_cast<unsigned char>(in->byte18);
    req.texture2 = static_cast<dice::hfe::geom::MemeTexture*>(tex2);
    for (int c = 0; c < 4; ++c) {
        req.corner[c].x = in->corners[c][0];
        req.corner[c].y = in->corners[c][1];
        req.corner[c].z = in->corners[c][2];
        req.corner[c].r = in->corners[c][3];
        req.corner[c].g = in->corners[c][4];
        req.corner[c].b = in->corners[c][5];
        req.corner[c].a = in->corners[c][6];
        req.corner[c].pad = 0.0f;
    }
    dice::hfe::geom::quadDrawerSubmit(drawer, tex, &req, u0, v0, u1, v1);
}
void qd_flush(void* drawer) { static_cast<QuadDrawer*>(drawer)->flush(); }
void qd_begin_frame(void* drawer) { static_cast<QuadDrawer*>(drawer)->beginFrame(); }
void qd_reset_state(void* drawer) { static_cast<QuadDrawer*>(drawer)->resetState(); }
void qd_end_frame(void* drawer) { static_cast<QuadDrawer*>(drawer)->endFrame(); }
void qd_core_event(void* drawer, int category, unsigned int id, unsigned char active) {
    static_cast<QuadDrawer*>(drawer)->handleECCoreEvent(category, id, &active);
}
void qd_on_lost(void* drawer) { static_cast<QuadDrawer*>(drawer)->onDeviceLost(); }
void qd_on_reset(void* drawer) { static_cast<QuadDrawer*>(drawer)->onDeviceReset(); }
void qd_get_state(void* drawer, QdState* out) {
    QuadDrawer* d = static_cast<QuadDrawer*>(drawer);
    out->base_pos = d->m_basePos;
    out->vertex_count = d->m_vertexCount;
    out->cached_present = d->m_cachedTexture ? 1 : 0;
    out->cached_engine = d->m_cachedTexture
        ? stub_texture_id(dice::hfe::geom::memeTextureEngineTexture(d->m_cachedTexture)) : 0;
    out->cached2_present = d->m_cachedTexture2 ? 1 : 0;
    out->cached2_engine = d->m_cachedTexture2
        ? stub_texture_id(dice::hfe::geom::memeTextureEngineTexture(d->m_cachedTexture2)) : 0;
    out->blend = d->m_cachedBlend;
    out->dw08 = d->m_cachedDw08;
    out->dw0c = d->m_cachedDw0C;
    out->dw10 = d->m_cachedDw10;
    out->dw14 = d->m_cachedDw14;
    out->byte18 = d->m_cachedByte18;
    out->half_u1 = d->m_halfTexelU1;
    out->half_u2 = d->m_halfTexelU2;
    out->half_v1 = d->m_halfTexelV1;
    out->half_v2 = d->m_halfTexelV2;
    out->vertex_capacity = 24576;
}
void qd_get_vertex(void* drawer, unsigned int index, float out[11]) {
    QuadDrawer* d = static_cast<QuadDrawer*>(drawer);
    if (index >= d->m_vertexCount) { std::memset(out, 0, 11 * sizeof(float)); return; }
    const QuadVertex& v = d->m_vertices[index];
    out[0] = v.x; out[1] = v.y; out[2] = v.z;
    out[3] = v.r; out[4] = v.g; out[5] = v.b; out[6] = v.a;
    out[7] = v.u1; out[8] = v.v1; out[9] = v.u2; out[10] = v.v2;
}
