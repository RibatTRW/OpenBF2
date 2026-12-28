// Standalone C++ gameswf oracle for blood/pkg/flash parity checks.
// Compiles directly against Code/BF2/External/gameswf and Code/BF2/External/base.
// Registers a render_handler that prints every draw call for N frames of a SWF movie.

#include "base/tu_file.h"
#include "base/image.h"
#include "gameswf/gameswf.h"
#include "gameswf/gameswf_types.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

namespace {

static std::string g_movie_path;

static tu_file* open_file_cb(const char* url) {
    FILE* f = std::fopen(url, "rb");
    if (!f) return nullptr;
    return new tu_file(f, false);
}

static void log_cb(bool error, const char* msg) {
    if (error && std::getenv("ORACLE_LOG")) {
        std::fprintf(stderr, "[gameswf] %s", msg);
    }
}

struct OracleBitmapInfo : public gameswf::bitmap_info {
    int id;
    int kind; // 0=empty, 1=alpha, 2=rgb, 3=rgba, 4=file
    int w, h;
    std::string path;
    OracleBitmapInfo(int id_, int kind_, int w_, int h_, const char* p = "")
        : id(id_), kind(kind_), w(w_), h(h_), path(p ? p : "") {}
    virtual int get_width() const { return w; }
    virtual int get_height() const { return h; }
};

struct OracleTextLine {
    int id;
    std::string font;
    int height_px;
    std::wstring text;
    float size;
    int size_flag;
};

static std::string wide_to_utf8(const wchar_t* ws) {
    if (!ws) return "";
    std::string out;
    for (const wchar_t* p = ws; *p; ++p) {
        unsigned int c = static_cast<unsigned int>(*p);
        if (c < 0x80) {
            out.push_back(static_cast<char>(c));
        } else if (c < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (c >> 6)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else if (c < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (c >> 12)));
            out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else {
            out.push_back('?');
        }
    }
    return out;
}

static float nz(float v) { return (v == 0.0f) ? 0.0f : v; }

static void print_matrix(const gameswf::matrix& m) {
    std::printf("m=[%.4f %.4f %.4f %.4f %.4f %.4f]",
        nz(m.m_[0][0]), nz(m.m_[0][1]), nz(m.m_[0][2]),
        nz(m.m_[1][0]), nz(m.m_[1][1]), nz(m.m_[1][2]));
}

static void print_cxform(const gameswf::cxform& cx) {
    std::printf("cx=[%.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f]",
        nz(cx.m_[0][0]), nz(cx.m_[1][0]), nz(cx.m_[2][0]), nz(cx.m_[3][0]),
        nz(cx.m_[0][1]), nz(cx.m_[1][1]), nz(cx.m_[2][1]), nz(cx.m_[3][1]));
}

class OracleRenderHandler : public gameswf::render_handler {
public:
    int next_bitmap_id = 1;
    int next_text_id = 1;
    bool emit_enabled = false;

    gameswf::matrix cur_matrix;
    gameswf::cxform cur_cxform;
    int cur_depth = 0;

    int fill_mode[2] = {0, 0}; // 0=none, 1=color, 2=bitmap
    gameswf::rgba fill_color[2];
    int fill_bitmap_id[2] = {0, 0};
    gameswf::matrix fill_bitmap_matrix[2];
    int fill_bitmap_wrap[2] = {0, 0};

    bool line_enabled = false;
    gameswf::rgba line_color;
    float line_width = 0.0f;

    virtual gameswf::bitmap_info* create_bitmap_info_empty() {
        return new OracleBitmapInfo(next_bitmap_id++, 0, 0, 0);
    }
    virtual gameswf::bitmap_info* create_bitmap_info_alpha(int w, int h, unsigned char* /*data*/) {
        return new OracleBitmapInfo(next_bitmap_id++, 1, w, h);
    }
    virtual gameswf::bitmap_info* create_bitmap_info_rgb(image::rgb* im) {
        return new OracleBitmapInfo(next_bitmap_id++, 2, im ? im->m_width : 0, im ? im->m_height : 0);
    }
    virtual gameswf::bitmap_info* create_bitmap_info_rgba(image::rgba* im) {
        return new OracleBitmapInfo(next_bitmap_id++, 3, im ? im->m_width : 0, im ? im->m_height : 0);
    }
    virtual gameswf::bitmap_info* create_bitmap_info_file(const char* path) {
        return new OracleBitmapInfo(next_bitmap_id++, 4, 0, 0, path);
    }
    virtual void delete_bitmap_info(gameswf::bitmap_info* /*bi*/) {
        // ~bitmap_info() calls delete_bitmap_info(this); do not delete bi again.
    }

    virtual void* text_create(const char* font_name, int height_px) {
        OracleTextLine* tl = new OracleTextLine();
        tl->id = next_text_id++;
        tl->font = font_name ? font_name : "";
        tl->height_px = height_px;
        tl->size = static_cast<float>(height_px);
        tl->size_flag = 0;
        return tl;
    }
    virtual void text_release(void* line) {
        delete static_cast<OracleTextLine*>(line);
    }
    virtual void text_set(void* line, const wchar_t* text) {
        if (!line) return;
        static_cast<OracleTextLine*>(line)->text = text ? text : L"";
    }
    virtual void text_set_size(void* line, float size, int flag) {
        if (!line) return;
        OracleTextLine* tl = static_cast<OracleTextLine*>(line);
        tl->size = size;
        tl->size_flag = flag;
    }
    virtual bool text_extent(void* line, int count, float* w, float* h) {
        if (!line) return false;
        OracleTextLine* tl = static_cast<OracleTextLine*>(line);
        int len = static_cast<int>(tl->text.size());
        if (count >= 0 && count < len) len = count;
        if (w) *w = static_cast<float>(len) * tl->size * 0.5f;
        if (h) *h = tl->size;
        return true;
    }
    virtual void text_draw(void* line, const gameswf::matrix* m, unsigned color, int flags) {
        if (!emit_enabled || !line) return;
        OracleTextLine* tl = static_cast<OracleTextLine*>(line);
        std::printf("TEXT font=\"%s\" px=%d size=%.2f color=%08x flags=%d ",
            tl->font.c_str(), tl->height_px, tl->size, color, flags);
        if (m) print_matrix(*m);
        else std::printf("m=null");
        std::printf(" text=\"%s\"\n", wide_to_utf8(tl->text.c_str()).c_str());
    }

    virtual void begin_display(
        gameswf::rgba bg,
        int vx0, int vy0, int vw, int vh,
        float x0, float x1, float y0, float y1) {
        if (!emit_enabled) return;
        std::printf("BEGIN bg=(%u,%u,%u,%u) vp=(%d,%d,%d,%d) rect=(%.1f,%.1f,%.1f,%.1f)\n",
            bg.m_r, bg.m_g, bg.m_b, bg.m_a, vx0, vy0, vw, vh, x0, x1, y0, y1);
    }
    virtual void end_display() {
        if (!emit_enabled) return;
        std::printf("END\n");
    }

    virtual void set_matrix(const gameswf::matrix& m) { cur_matrix = m; }
    virtual void set_cxform(const gameswf::cxform& cx) { cur_cxform = cx; }
    virtual void set_depth(int depth) { cur_depth = depth; }

    virtual void fill_style_disable(int side) {
        if (side == 0 || side == 1) fill_mode[side] = 0;
    }
    virtual void fill_style_color(int side, gameswf::rgba color) {
        if (side == 0 || side == 1) {
            fill_mode[side] = 1;
            fill_color[side] = color;
        }
    }
    virtual void fill_style_bitmap(int side, const gameswf::bitmap_info* bi,
                                   const gameswf::matrix& m, bitmap_wrap_mode wm) {
        if (side == 0 || side == 1) {
            fill_mode[side] = 2;
            const OracleBitmapInfo* obi = dynamic_cast<const OracleBitmapInfo*>(bi);
            fill_bitmap_id[side] = obi ? obi->id : 0;
            fill_bitmap_matrix[side] = m;
            fill_bitmap_wrap[side] = static_cast<int>(wm);
        }
    }

    virtual void line_style_disable() { line_enabled = false; }
    virtual void line_style_color(gameswf::rgba color) { line_enabled = true; line_color = color; }
    virtual void line_style_width(float width) { line_width = width; }

    virtual void draw_mesh_strip(const void* coords, int vertex_count) {
        if (!emit_enabled) return;
        const Sint16* pts = static_cast<const Sint16*>(coords);
        std::printf("MESH depth=%d v=%d fill=", cur_depth, vertex_count);
        if (fill_mode[0] == 1) {
            std::printf("color(%u,%u,%u,%u) ", fill_color[0].m_r, fill_color[0].m_g, fill_color[0].m_b, fill_color[0].m_a);
        } else if (fill_mode[0] == 2) {
            std::printf("bmp(id=%d,wm=%d,", fill_bitmap_id[0], fill_bitmap_wrap[0]);
            print_matrix(fill_bitmap_matrix[0]);
            std::printf(") ");
        } else {
            std::printf("none ");
        }
        print_matrix(cur_matrix);
        std::printf(" ");
        print_cxform(cur_cxform);
        // Hash + first/last coords so every vertex is verified without huge stdout
        unsigned int h = 2166136261u;
        for (int i = 0; i < vertex_count * 2; ++i) {
            h ^= static_cast<unsigned int>(static_cast<Uint16>(pts[i]));
            h *= 16777619u;
        }
        if (vertex_count > 0) {
            std::printf(" pts_hash=%08x p0=(%d,%d) pn=(%d,%d)\n",
                h, pts[0], pts[1], pts[(vertex_count - 1) * 2], pts[(vertex_count - 1) * 2 + 1]);
        } else {
            std::printf(" pts_hash=%08x\n", h);
        }
    }

    virtual void draw_line_strip(const void* coords, int vertex_count) {
        if (!emit_enabled) return;
        const Sint16* pts = static_cast<const Sint16*>(coords);
        std::printf("LINE depth=%d v=%d color=(%u,%u,%u,%u) w=%.2f ",
            cur_depth, vertex_count, line_color.m_r, line_color.m_g, line_color.m_b, line_color.m_a, line_width);
        print_matrix(cur_matrix);
        std::printf(" ");
        print_cxform(cur_cxform);
        unsigned int h = 2166136261u;
        for (int i = 0; i < vertex_count * 2; ++i) {
            h ^= static_cast<unsigned int>(static_cast<Uint16>(pts[i]));
            h *= 16777619u;
        }
        if (vertex_count > 0) {
            std::printf(" pts_hash=%08x p0=(%d,%d) pn=(%d,%d)\n",
                h, pts[0], pts[1], pts[(vertex_count - 1) * 2], pts[(vertex_count - 1) * 2 + 1]);
        } else {
            std::printf(" pts_hash=%08x\n", h);
        }
    }

    virtual void draw_bitmap(
        const gameswf::matrix& m,
        const gameswf::bitmap_info* bi,
        const gameswf::rect& coords,
        const gameswf::rect& uv_coords,
        gameswf::rgba color) {
        if (!emit_enabled) return;
        const OracleBitmapInfo* obi = dynamic_cast<const OracleBitmapInfo*>(bi);
        std::printf("BITMAP id=%d ", obi ? obi->id : 0);
        print_matrix(m);
        std::printf(" coords=(%.2f,%.2f,%.2f,%.2f) uv=(%.4f,%.4f,%.4f,%.4f) color=(%u,%u,%u,%u)\n",
            coords.m_x_min, coords.m_x_max, coords.m_y_min, coords.m_y_max,
            uv_coords.m_x_min, uv_coords.m_x_max, uv_coords.m_y_min, uv_coords.m_y_max,
            color.m_r, color.m_g, color.m_b, color.m_a);
    }

    virtual void set_antialiased(bool /*enable*/) {}
    virtual void begin_submit_mask() {
        if (emit_enabled) std::printf("MASK_BEGIN\n");
    }
    virtual void end_submit_mask() {
        if (emit_enabled) std::printf("MASK_END\n");
    }
    virtual void disable_mask() {
        if (emit_enabled) std::printf("MASK_DISABLE\n");
    }
};

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: flash_oracle <movie.swf> [frames=20]\n");
        return 2;
    }
    g_movie_path = argv[1];
    int num_frames = (argc >= 3) ? std::atoi(argv[2]) : 20;

    OracleRenderHandler handler;
    gameswf::register_file_opener_callback(open_file_cb);
    gameswf::register_log_callback(log_cb);
    gameswf::set_render_handler(&handler);

    gameswf::movie_definition* def = gameswf::create_movie(g_movie_path.c_str());
    if (!def) {
        std::fprintf(stderr, "failed to load %s\n", g_movie_path.c_str());
        return 1;
    }

    gameswf::movie_interface* mov = def->create_instance();
    if (!mov) {
        std::fprintf(stderr, "failed to create instance for %s\n", g_movie_path.c_str());
        return 1;
    }

    int w = static_cast<int>(def->get_width_pixels());
    int h = static_cast<int>(def->get_height_pixels());
    float fps = def->get_frame_rate();
    if (fps <= 0.0f) fps = 30.0f;
    mov->set_display_viewport(0, 0, w, h);

    std::printf("HEADER ver=%d w=%d h=%d fps=%.2f frames=%d\n",
        def->get_version(), w, h, fps, def->get_frame_count());

    handler.emit_enabled = true;
    const float dt = 1.0f / fps;
    for (int f = 0; f < num_frames; ++f) {
        std::printf("FRAME %d\n", f);
        mov->advance(dt);
        mov->display();
    }
    handler.emit_enabled = false;

    mov->drop_ref();
    def->drop_ref();
    gameswf::clear();
    return 0;
}
