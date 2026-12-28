#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct StubEvent {
    uint8_t name;
    uint8_t kind;
    int32_t ival;
    uint32_t n;
    float vals[64];
};

extern std::vector<StubEvent> g_events;
void stub_clear_events();
void stub_register_loaded(const std::string& name, int w, int h);
int stub_register_atlas(const std::string& key, const std::string& page, int pw, int ph,
                        float uoff, float voff, float width, float height);
int stub_texture_id(void* ptr);
int stub_loaded_id(const std::string& name);
const unsigned char* stub_buffer_data(void* wrapper, size_t* size);
void* stub_custom_matrix_ptr();

struct StubQdBatch {
    uint32_t base;
    uint32_t count;
    uint32_t pass;
    std::vector<float> verts;   // 11 floats per vertex
};
extern std::vector<StubQdBatch> g_qd_batches;

struct StubFsDraw {
    uint32_t base;
    uint32_t vertex_count;
    uint32_t start_index;
    uint32_t primitive_count;
    std::vector<float> verts;   // 6 floats per vertex
    std::vector<uint16_t> indices;
};
extern std::vector<StubFsDraw> g_fs_draws;
void stub_clear_batches();
