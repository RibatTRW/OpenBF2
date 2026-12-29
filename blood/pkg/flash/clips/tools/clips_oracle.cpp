// C++ gameswf oracle for the movie clip script side. Reads the same command script as
// blood/pkg/flash/clips/tool.blood and prints the C++ classes' answers.
#include "base/tu_file.h"
#include "base/image.h"
#include "gameswf/gameswf.h"
#include "gameswf/gameswf_types.h"
#include "gameswf/gameswf_impl.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>

namespace {
static tu_file* open_file_cb(const char* url) {
    FILE* f = std::fopen(url, "rb");
    if (!f) return nullptr;
    return new tu_file(f, false);
}
static void log_cb(bool, const char*) {}

struct Info : public gameswf::bitmap_info {
    int id, kind, w, h;
    Info(int i, int k, int ww, int hh) : id(i), kind(k), w(ww), h(hh) {}
    virtual int get_width() const { return w; }
    virtual int get_height() const { return h; }
};
struct TextLine { int id; std::string font; int height_px; std::wstring text; float size; int size_flag; };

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

class Handler : public gameswf::render_handler {
public:
    int next_bmp = 1, next_text = 1;
    bool emit = false;
    gameswf::matrix cur_matrix;
    gameswf::cxform cur_cx;
    int cur_depth = 0;
    int fill_mode[2] = {0, 0};
    gameswf::rgba fill_color[2];
    int fill_bmp[2] = {0, 0};
    gameswf::matrix fill_bm[2];
    int fill_wrap[2] = {0, 0};
    bool line_en = false;
    gameswf::rgba line_color;
    float line_width = 0;

    virtual gameswf::bitmap_info* create_bitmap_info_empty() { return new Info(next_bmp++, 0, 0, 0); }
    virtual gameswf::bitmap_info* create_bitmap_info_alpha(int w, int h, unsigned char*) { return new Info(next_bmp++, 1, w, h); }
    virtual gameswf::bitmap_info* create_bitmap_info_rgb(image::rgb* im) { return new Info(next_bmp++, 2, im ? im->m_width : 0, im ? im->m_height : 0); }
    virtual gameswf::bitmap_info* create_bitmap_info_rgba(image::rgba* im) { return new Info(next_bmp++, 3, im ? im->m_width : 0, im ? im->m_height : 0); }
    virtual gameswf::bitmap_info* create_bitmap_info_file(const char* p) { return new Info(next_bmp++, 4, 0, 0); (void)p; }
    virtual void delete_bitmap_info(gameswf::bitmap_info*) {}
    virtual void* text_create(const char* font_name, int height_px) {
        TextLine* t = new TextLine(); t->id = next_text++; t->font = font_name ? font_name : "";
        t->height_px = height_px; t->size = (float)height_px; t->size_flag = 0; return t;
    }
    virtual void text_release(void* p) { delete (TextLine*)p; }
    virtual void text_set(void* p, const wchar_t* s) { if (p) ((TextLine*)p)->text = s ? s : L""; }
    virtual void text_set_size(void* p, float s, int f) { if (p) { ((TextLine*)p)->size = s; ((TextLine*)p)->size_flag = f; } }
    virtual bool text_extent(void* p, int count, float* w, float* h) {
        if (!p) return false;
        TextLine* t = (TextLine*)p; int len = (int)t->text.size();
        if (count >= 0 && count < len) len = count;
        if (w) *w = (float)len * t->size * 0.5f;
        if (h) *h = t->size;
        return true;
    }
    virtual void text_draw(void* p, const gameswf::matrix* m, unsigned color, int flags) {
        if (!emit || !p) return;
        TextLine* t = (TextLine*)p;
        std::string out;
        for (wchar_t c : t->text) {
            unsigned int u = (unsigned int)c;
            if (u < 0x80) out.push_back((char)u);
            else if (u < 0x800) { out.push_back((char)(0xC0 | (u >> 6))); out.push_back((char)(0x80 | (u & 0x3F))); }
            else { out.push_back((char)(0xE0 | (u >> 12))); out.push_back((char)(0x80 | ((u >> 6) & 0x3F))); out.push_back((char)(0x80 | (u & 0x3F))); }
        }
        std::printf("TEXT font=\"%s\" px=%d size=%.2f color=%08x flags=%d ", t->font.c_str(), t->height_px, t->size, color, flags);
        if (m) print_matrix(*m); else std::printf("m=null");
        std::printf(" text=\"%s\"\n", out.c_str());
    }
    virtual void begin_display(gameswf::rgba bg, int vx0, int vy0, int vw, int vh, float x0, float x1, float y0, float y1) {
        if (!emit) return;
        std::printf("BEGIN bg=(%u,%u,%u,%u) vp=(%d,%d,%d,%d) rect=(%.1f,%.1f,%.1f,%.1f)\n",
            bg.m_r, bg.m_g, bg.m_b, bg.m_a, vx0, vy0, vw, vh, x0, x1, y0, y1);
    }
    virtual void end_display() { if (emit) std::printf("END\n"); }
    virtual void set_matrix(const gameswf::matrix& m) { cur_matrix = m; }
    virtual void set_cxform(const gameswf::cxform& cx) { cur_cx = cx; }
    virtual void set_depth(int d) { cur_depth = d; }
    virtual void fill_style_disable(int s) { if (s == 0 || s == 1) fill_mode[s] = 0; }
    virtual void fill_style_color(int s, gameswf::rgba c) { if (s == 0 || s == 1) { fill_mode[s] = 1; fill_color[s] = c; } }
    virtual void fill_style_bitmap(int s, const gameswf::bitmap_info* bi, const gameswf::matrix& m, bitmap_wrap_mode wm) {
        if (s == 0 || s == 1) {
            fill_mode[s] = 2; const Info* oi = dynamic_cast<const Info*>(bi);
            fill_bmp[s] = oi ? oi->id : 0; fill_bm[s] = m; fill_wrap[s] = (int)wm;
        }
    }
    virtual void line_style_disable() { line_en = false; }
    virtual void line_style_color(gameswf::rgba c) { line_en = true; line_color = c; }
    virtual void line_style_width(float w) { line_width = w; }
    unsigned hash_coords(const Sint16* pts, int n) {
        unsigned h = 2166136261u;
        for (int i = 0; i < n * 2; ++i) { h ^= (unsigned)(Uint16)pts[i]; h *= 16777619u; }
        return h;
    }
    virtual void draw_mesh_strip(const void* coords, int vc) {
        if (!emit) return;
        const Sint16* pts = (const Sint16*)coords;
        std::printf("MESH depth=%d v=%d fill=", cur_depth, vc);
        if (fill_mode[0] == 1) std::printf("color(%u,%u,%u,%u) ", fill_color[0].m_r, fill_color[0].m_g, fill_color[0].m_b, fill_color[0].m_a);
        else if (fill_mode[0] == 2) { std::printf("bmp(id=%d,wm=%d,", fill_bmp[0], fill_wrap[0]); print_matrix(fill_bm[0]); std::printf(") "); }
        else std::printf("none ");
        print_matrix(cur_matrix); std::printf(" "); print_cxform(cur_cx);
        unsigned h = hash_coords(pts, vc);
        if (vc > 0) std::printf(" pts_hash=%08x p0=(%d,%d) pn=(%d,%d)\n", h, pts[0], pts[1], pts[(vc - 1) * 2], pts[(vc - 1) * 2 + 1]);
        else std::printf(" pts_hash=%08x\n", h);
    }
    virtual void draw_line_strip(const void* coords, int vc) {
        if (!emit) return;
        const Sint16* pts = (const Sint16*)coords;
        std::printf("LINE depth=%d v=%d color=(%u,%u,%u,%u) w=%.2f ", cur_depth, vc,
            line_color.m_r, line_color.m_g, line_color.m_b, line_color.m_a, line_width);
        print_matrix(cur_matrix); std::printf(" "); print_cxform(cur_cx);
        unsigned h = hash_coords(pts, vc);
        if (vc > 0) std::printf(" pts_hash=%08x p0=(%d,%d) pn=(%d,%d)\n", h, pts[0], pts[1], pts[(vc - 1) * 2], pts[(vc - 1) * 2 + 1]);
        else std::printf(" pts_hash=%08x\n", h);
    }
    virtual void draw_bitmap(const gameswf::matrix& m, const gameswf::bitmap_info* bi, const gameswf::rect& coords, const gameswf::rect& uv, gameswf::rgba color) {
        if (!emit) return;
        const Info* oi = dynamic_cast<const Info*>(bi);
        std::printf("BITMAP id=%d ", oi ? oi->id : 0);
        print_matrix(m);
        std::printf(" coords=(%.2f,%.2f,%.2f,%.2f) uv=(%.4f,%.4f,%.4f,%.4f) color=(%u,%u,%u,%u)\n",
            coords.m_x_min, coords.m_x_max, coords.m_y_min, coords.m_y_max,
            uv.m_x_min, uv.m_x_max, uv.m_y_min, uv.m_y_max, color.m_r, color.m_g, color.m_b, color.m_a);
    }
    virtual void set_antialiased(bool) {}
    virtual void begin_submit_mask() { if (emit) std::printf("MASK_BEGIN\n"); }
    virtual void end_submit_mask() { if (emit) std::printf("MASK_END\n"); }
    virtual void disable_mask() { if (emit) std::printf("MASK_DISABLE\n"); }
};

static std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out; std::string cur;
    for (char c : s) { if (c == sep) { out.push_back(cur); cur.clear(); } else cur.push_back(c); }
    out.push_back(cur); return out;
}

static gameswf::movie* resolve(gameswf::movie* root, const std::string& path) {
    gameswf::movie* cur = root;
    for (const std::string& seg : split(path, '.')) {
        if (seg.empty() || seg == "_root" || seg == "root") continue;
        cur = cur->get_relative_target(tu_string(seg.c_str()));
        if (!cur) return nullptr;
    }
    return cur;
}

static void print_val(const gameswf::as_value& v, std::string& out) {
    char buf[256];
    switch (v.get_type()) {
        case gameswf::as_value::UNDEFINED: out = "undef"; break;
        case gameswf::as_value::NULLTYPE: out = "null"; break;
        case gameswf::as_value::BOOLEAN: out = v.to_bool() ? "bool:1" : "bool:0"; break;
        case gameswf::as_value::STRING: out = "str:"; out += v.to_string(); break;
        case gameswf::as_value::NUMBER: std::snprintf(buf, sizeof buf, "num:%.4f", v.to_number()); out = buf; break;
        case gameswf::as_value::OBJECT: out = v.m_object_value ? "obj" : "obj:null"; break;
        default: out = "other"; break;
    }
}

static gameswf::as_value typed(const std::string& s) {
    gameswf::as_value v;
    if (s.size() >= 2 && s[0] == 's' && s[1] == ':') v.set_string(s.substr(2).c_str());
    else if (s.size() >= 2 && s[0] == 'b' && s[1] == ':') v.set_bool(s.size() > 2 && s[2] == '1');
    else if (s.size() >= 2 && s[0] == 'n' && s[1] == ':') v.set_double(std::atof(s.substr(2).c_str()));
    else v.set_string(s.c_str());
    return v;
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: clips_oracle <movie.swf> <commands.txt>\n"); return 2; }
    Handler handler;
    gameswf::register_file_opener_callback(open_file_cb);
    gameswf::register_log_callback(log_cb);
    gameswf::set_render_handler(&handler);
    gameswf::movie_definition* def = gameswf::create_movie(argv[1]);
    if (!def) { std::fprintf(stderr, "failed to load %s\n", argv[1]); return 1; }
    gameswf::movie_interface* mov = def->create_instance();
    if (!mov) { std::fprintf(stderr, "failed to create instance\n"); return 1; }
    int w = (int)def->get_width_pixels(), h = (int)def->get_height_pixels();
    mov->set_display_viewport(0, 0, w, h);
    gameswf::movie* root = mov->get_root_movie();

    std::ifstream in(argv[2]);
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (line.empty()) continue;
        std::vector<std::string> p = split(line, ' ');
        const std::string& cmd = p[0];
        if (cmd == "advance") { mov->advance((float)std::atof(p[1].c_str())); }
        else if (cmd == "render") { handler.emit = true; mov->display(); handler.emit = false; }
        else if (cmd == "mouse") { mov->notify_mouse_state(std::atoi(p[1].c_str()), std::atoi(p[2].c_str()), std::atoi(p[3].c_str())); }
        else if (cmd == "frame") {
            gameswf::movie* c = resolve(root, p[1]);
            std::printf("FRAME %s %d\n", p[1].c_str(), c ? c->get_current_frame() : -1);
        } else if (cmd == "state") {
            gameswf::movie* c = resolve(root, p[1]);
            std::printf("STATE %s\n", p[1].c_str());
            if (c) {
                const char* props[] = {"_x","_y","_xscale","_yscale","_rotation","_alpha","_visible","_currentframe","_totalframes","_width","_height","_name","_target"};
                for (const char* prop : props) {
                    gameswf::as_value v;
                    bool ok = c->get_member(tu_stringi(prop), &v);
                    std::string vs;
                    if (ok) print_val(v, vs); else vs = "undef";
                    std::printf("%s=%s\n", prop, vs.c_str());
                }
            }
        } else if (cmd == "bounds") {
            gameswf::movie* c = resolve(root, p[1]);
            std::printf("BOUNDS %s", p[1].c_str());
            gameswf::character* ch = c ? c->cast_to_character() : nullptr;
            if (ch) std::printf(" width=%.4f height=%.4f", (double)ch->get_width(), (double)ch->get_height());
            else std::printf(" missing");
            std::printf("\n");
        } else if (cmd == "get") {
            gameswf::movie* c = resolve(root, p[1]);
            std::printf("GET %s %s=", p[1].c_str(), p[2].c_str());
            if (c) {
                gameswf::as_value v;
                if (c->get_member(tu_stringi(p[2].c_str()), &v)) { std::string vs; print_val(v, vs); std::printf("%s", vs.c_str()); }
                else std::printf("undef");
            } else std::printf("missing");
            std::printf("\n");
        } else if (cmd == "set") {
            gameswf::movie* c = resolve(root, p[1]);
            if (c) {
                gameswf::as_value v = typed(p.size() > 3 ? p[3] : "s:");
                c->set_member(tu_stringi(p[2].c_str()), v);
            }
        } else if (cmd == "goto") {
            gameswf::movie* c = resolve(root, p[1]);
            if (c) c->goto_frame(std::atoi(p[2].c_str()));
        } else if (cmd == "gotoapply") {
            gameswf::movie* c = resolve(root, p[1]);
            if (c) c->apply_goto_frame(std::atoi(p[2].c_str()));
        } else if (cmd == "gotolabel") {
            gameswf::movie* c = resolve(root, p[1]);
            if (c) c->goto_labeled_frame(p[2].c_str());
        } else if (cmd == "quelabel") {
            gameswf::movie* c = resolve(root, p[1]);
            if (c) c->queue_goto_labeled_frame(p[2].c_str());
        } else if (cmd == "call") {
            gameswf::movie* c = resolve(root, p[1]);
            if (c) {
                std::string expr = p[2];
                for (size_t i = 3; i < p.size(); ++i) {
                    expr += " ";
                    const std::string& a = p[i];
                    if (a.size() >= 2 && a[0] == 's' && a[1] == ':') expr += "'" + a.substr(2) + "'";
                    else if (a.size() >= 2 && a[0] == 'b' && a[1] == ':') expr += (a.size() > 2 && a[2] == '1') ? "1" : "0";
                    else if (a.size() >= 2 && a[0] == 'n' && a[1] == ':') expr += a.substr(2);
                    else expr += a;
                }
                c->call_method(expr.c_str());
            }
        } else if (cmd == "maskstate") {
            gameswf::movie* t = resolve(root, p[1]);
            std::printf("MASKSTATE %s target=", p[1].c_str());
            gameswf::character* tc = t ? t->cast_to_character() : nullptr;
            if (!tc) std::printf("missing");
            else {
                gameswf::character* mk = tc->get_mask();
                if (!mk) std::printf("none");
                else std::printf("%s only=%d", mk->get_name().c_str(), mk->is_mask_only() ? 1 : 0);
                std::printf(" self=%d", tc->is_mask_only() ? 1 : 0);
            }
            std::printf("\n");
        } else if (cmd == "mask") {
            gameswf::movie* t = resolve(root, p[1]);
            gameswf::movie* mk = resolve(root, p[2]);
            gameswf::character* tc = t ? t->cast_to_character() : nullptr;
            gameswf::character* mc = mk ? mk->cast_to_character() : nullptr;
            if (tc) tc->set_mask(mc);
        }
    }
    mov->drop_ref();
    def->drop_ref();
    gameswf::clear();
    return 0;
}
