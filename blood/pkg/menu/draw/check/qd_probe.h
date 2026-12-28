#pragma once
#include <cstdint>

struct QdRequestFlat {
    int has_clip;
    float cx, cy, cw, ch;
    int blend_byte;
    uint32_t dw08, dw0c, dw10, dw14;
    int byte18;
    float corners[4][7];
};

struct QdState {
    uint32_t base_pos;
    uint32_t vertex_count;
    int cached_present;
    int cached_engine;
    int cached2_present;
    int cached2_engine;
    uint32_t blend;
    uint32_t dw08, dw0c, dw10, dw14;
    uint32_t byte18;
    float half_u1, half_u2, half_v1, half_v2;
    uint32_t vertex_capacity;
};

void* qd_create();
void qd_submit_flat(void* drawer, void* tex, void* tex2, const QdRequestFlat* req,
                    float u0, float v0, float u1, float v1);
void qd_flush(void* drawer);
void qd_begin_frame(void* drawer);
void qd_reset_state(void* drawer);
void qd_end_frame(void* drawer);
void qd_core_event(void* drawer, int category, unsigned int id, unsigned char active);
void qd_on_lost(void* drawer);
void qd_on_reset(void* drawer);
void qd_get_state(void* drawer, QdState* out);
void qd_get_vertex(void* drawer, unsigned int index, float out[11]);
