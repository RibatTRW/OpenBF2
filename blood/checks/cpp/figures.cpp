// Plays a script of calls on the HUD's blink controllers, colour tables, widescreen layout,
// occupied-vehicle data and node, and prints every field after each call. checks/programs/check_figures
// plays the same script in Blood and must print the same.
//
// Usage: figures <blink|colors|widescreen|occupied> <script>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>
#define protected public
#define private public
#include "Core/BuildConfig.h"
#if !DEDICATED
#include "Menu/HudBlinker.h"
#include "Menu/HudColors.h"
#include "Menu/HudWidescreen.h"
#include "Menu/BfOccupiedVehicleData.h"
#include "Menu/BfOccupiedVehicleNode.h"
#include "External/BFMeme/System.h"
#include "External/BFMeme/TransformLayout.h"
#include "External/BFMeme/Node.h"
#include "External/BFMeme/Stream.h"
#include "External/BFMeme/Quad.h"
#include "External/BFMeme/Data.h"
#include "External/BFMeme/TypeDescriptor.h"
#include "External/BFMeme/NamedObjectRegistry.h"
#endif
#undef private
#undef protected
using namespace dice::hfe::hud;
#if !DEDICATED
namespace dice { namespace hfe { namespace hud { class BF2HudManager; } } }
namespace dice { namespace hfe { hud::BF2HudManager* hudManager = nullptr; } }
namespace dice { namespace meme { TransformBoundsFilter transformBoundsFilter = nullptr; } }
#endif
static unsigned bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }
static float at_bits(unsigned u) { float f; std::memcpy(&f, &u, 4); return f; }
static std::string sb(float f) { char b[32]; std::snprintf(b, sizeof b, "%u", bits(f)); return b; }

#if !DEDICATED
namespace {
struct RecordingSystem : public dice::meme::System {
    dice::meme::NameTreeRoot root;
    std::vector<std::string> loaded;
    struct Draw { int texture; float x[4], y[4], z[4], r, g, b, a; bool has_clip; };
    std::vector<Draw> drawn;
    RecordingSystem() : dice::meme::System(800, 600) { m_registry = &root; }
    dice::meme::TextureHandle loadTexture(const char* name, bool) override {
        std::string path = name ? name : "";
        loaded.push_back(path);
        static const char* const paths[8] = {
            "Ingame/GeneralIcons/empty.tga",
            "Ingame/Vehicles/Icons/Hud/Positions/vehiclePositionPlayerGreen.tga",
            "Ingame/Vehicles/Icons/Hud/Positions/vehiclePositionPlayerBlue.tga",
            "Ingame/Vehicles/Icons/Hud/Positions/vehiclePositionPlayerRed.tga",
            "Ingame/Vehicles/Icons/Hud/Positions/vehiclePositionEmpty.tga",
            "Ingame/Vehicles/Icons/Hud/Positions/vehiclePositionTeamBlue.tga",
            "Ingame/Vehicles/Icons/Hud/Positions/vehiclePositionTeamRed.tga",
            "Ingame/Vehicles/Icons/Hud/Positions/vehiclePositionSquad.tga",
        };
        for (int i = 0; i < 8; ++i) if (path == paths[i]) return i + 1;
        return 99;
    }
    bool drawTexture(dice::meme::TextureHandle texture, dice::meme::Quad* q) override {
        Draw d; d.texture = texture; d.has_clip = q->clip != nullptr;
        for (int i = 0; i < 4; ++i) {
            d.x[i] = q->corners[i].x; d.y[i] = q->corners[i].y; d.z[i] = q->corners[i].z;
        }
        const auto& c = q->corners[0].color;
        d.r = c.r; d.g = c.g; d.b = c.b; d.a = c.a;
        drawn.push_back(d);
        return true;
    }
};

struct RecordingStream : public dice::meme::Stream {
    std::string visited;
    bool isPassive() override { visited += "P"; return true; }
    bool streamInt(int*, const char* label) override { visited += "i:" + std::string(label ? label : "") + ";"; return true; }
    bool streamBool(bool*, const char* label) override { visited += "b:" + std::string(label ? label : "") + ";"; return true; }
    bool streamData(dice::meme::System*, dice::meme::Data*& data, const char* label, dice::meme::TypeDescriptor*) override {
        visited += "d:" + std::string(label ? label : "") + "=" + (data ? data->getName() : "null") + ";";
        return true;
    }
    bool streamNode0x88(dice::meme::System*, dice::meme::Node*&, const char* label, dice::meme::TypeDescriptor*) override {
        visited += "n:" + std::string(label ? label : "") + ";";
        return true;
    }
};

void blink(const char* path) {
    std::ifstream script(path);
    std::string line;
    struct Entry { char kind; HudBlinker* base; HudBlinker* derived; };
    std::vector<Entry*> all;
    std::vector<int> ints;
    auto print = [&]() {
        for (auto* e : all) {
            if (e->kind == 'f') {
                auto* f = static_cast<HudFloatBlinker*>(e->derived);
                std::printf("F %u %u", bits(f->m_elapsed), bits(f->m_floatOutput ? *f->m_floatOutput : 0.0f));
                std::printf(" |");
            } else {
                std::printf("%c %u %d", e->kind, bits(e->base->m_elapsed), (e->base->m_output && *e->base->m_output) ? 1 : 0);
                std::printf(" |");
            }
        }
        std::printf("\n");
    };
    while (std::getline(script, line)) {
        std::istringstream in(line);
        std::string op; in >> op;
        if (op == "new") {
            for (auto* e : all) delete e->derived;
            all.clear();
            std::printf("new\n");
            continue;
        }
        if (op == "n" || op == "h" || op == "f") {
            if (op == "f") {
                int has_gate, gate, gate_val, has_out; unsigned outb, period; int smooth;
                in >> has_gate >> gate >> gate_val >> has_out >> outb >> period >> smooth;
                bool* g = has_gate ? new bool(gate != 0) : nullptr;
                float* out = has_out ? new float(at_bits(outb)) : nullptr;
                auto* b = new HudFloatBlinker(g, out, gate_val != 0, at_bits(period), smooth != 0);
                all.push_back(new Entry{'f', b, b});
            } else {
                int has_src, has_out, adaptive; unsigned sb, maxb, minb, perb, otherb;
                in >> has_src >> has_out >> maxb >> minb >> perb >> otherb >> adaptive;
                float* src = has_src ? new float(0.0f) : nullptr;
                bool* out = has_out ? new bool(false) : nullptr;
                HudBlinker* b;
                if (op == "n") b = new HudBlinker(src, out, at_bits(maxb), at_bits(minb), at_bits(perb), at_bits(otherb), adaptive != 0);
                else b = new HudHighBlinker(src, out, at_bits(maxb), at_bits(minb), at_bits(perb), at_bits(otherb), adaptive != 0);
                all.push_back(new Entry{op == "n" ? 'n' : 'h', b, b});
            }
            print();
            continue;
        }
        if (op == "src") {
            int i; unsigned v; in >> i >> v;
            if (all[i]->kind == 'f') static_cast<HudFloatBlinker*>(all[i]->derived)->m_source = nullptr;
            else { auto* b = all[i]->base; if (!b->m_source) b->m_source = new float(0); *b->m_source = at_bits(v); }
            print(); continue;
        }
        if (op == "out") {
            int i; unsigned v; in >> i >> v;
            if (all[i]->kind == 'f') { auto* f = static_cast<HudFloatBlinker*>(all[i]->derived); if (!f->m_floatOutput) f->m_floatOutput = new float(0); *f->m_floatOutput = at_bits(v); }
            else { auto* b = all[i]->base; if (!b->m_output) b->m_output = new bool(false); *b->m_output = at_bits(v) != 0.0f; }
            print(); continue;
        }
        if (op == "gate") {
            int i, v; in >> i >> v;
            if (all[i]->kind == 'f') {
                auto* f = static_cast<HudFloatBlinker*>(all[i]->derived);
                if (!f->m_gate) f->m_gate = new bool(false);
                *f->m_gate = v != 0;
            }
            print(); continue;
        }
        if (op == "up") {
            unsigned dt; in >> dt;
            for (auto* e : all) {
                if (e->kind == 'f') static_cast<HudFloatBlinker*>(e->derived)->update(at_bits(dt));
                else if (e->kind == 'h') static_cast<HudHighBlinker*>(e->derived)->update(at_bits(dt));
                else e->base->update(at_bits(dt));
            }
            print(); continue;
        }
        if (op == "flush") { std::printf("flush\n"); continue; }
    }
}

void colors() {
    auto print4 = [](const char* name, dice::meme::Color* c) {
        std::printf("%s", name);
        for (int i = 0; i < 4; ++i) std::printf(" %u,%u,%u,%u", bits(c[i].r), bits(c[i].g), bits(c[i].b), bits(c[i].a));
        std::printf("\n");
    };
    print4("teamTopColors", teamTopColors); print4("ticketColors", ticketColors);
    print4("textColors", textColors); print4("brightColors", brightColors);
    print4("defaultChatColors", defaultChatColors); print4("squadChatColors", squadChatColors);
    print4("categoryThreeChatColors", categoryThreeChatColors); print4("scoreboardNameColors", scoreboardNameColors);
    print4("scoreboardSquadColors", scoreboardSquadColors); print4("scoreboardDeadColors", scoreboardDeadColors);
    print4("scoreboardColors", scoreboardColors); print4("miniControlPointColors", miniControlPointColors);
    print4("mapObjectColors", mapObjectColors); print4("mapSelectedColors", mapSelectedColors);
    print4("mapWhiteColors", mapWhiteColors); print4("mapNeutralColors", mapNeutralColors);
    print4("mapTimedColors", mapTimedColors); print4("mapAlertColors", mapAlertColors);
    print4("mapAirstrikeColors", mapAirstrikeColors);
    std::printf("mapOrderColors");
    for (int i = 0; i < 11; ++i) std::printf(" %u,%u,%u,%u", bits(mapOrderColors[i].r), bits(mapOrderColors[i].g), bits(mapOrderColors[i].b), bits(mapOrderColors[i].a));
    std::printf("\nmapSquadRequestColors");
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 2; ++j)
        std::printf(" %u,%u,%u,%u", bits(mapSquadRequestColors[i][j].r), bits(mapSquadRequestColors[i][j].g), bits(mapSquadRequestColors[i][j].b), bits(mapSquadRequestColors[i][j].a));
    std::printf("\n");
    print4("squadInviteColors", squadInviteColors);
    auto print2 = [](const char* name, dice::meme::Color* c) {
        std::printf("%s", name);
        for (int i = 0; i < 2; ++i) std::printf(" %u,%u,%u,%u", bits(c[i].r), bits(c[i].g), bits(c[i].b), bits(c[i].a));
        std::printf("\n");
    };
    print2("commanderIconColors", commanderIconColors); print2("commanderFrameColors", commanderFrameColors);
    print2("commanderCellColors", commanderCellColors); print2("commanderSquadIconColors", commanderSquadIconColors);
    print2("commanderNumberColors", commanderNumberColors); print2("commanderRowFrameColors", commanderRowFrameColors);
    print2("commanderHighlightColors", commanderHighlightColors);
    const auto& cc = commanderChatColor;
    std::printf("commanderChatColor %u,%u,%u,%u\n", bits(cc.r), bits(cc.g), bits(cc.b), bits(cc.a));
}

struct WsState { bool vanilla = false; std::map<int, float> systems; };
void ws(const char* path) {
    std::ifstream script(path);
    std::string line;
    WsState w;
    auto print = [&]() {
        std::printf("state");
        for (auto& kv : w.systems) std::printf(" %d=%u", kv.first, bits(kv.second));
        std::printf("\n");
    };
    auto enabled = [&](int id) { return w.systems.find(id) != w.systems.end(); };
    auto width = [&](int id) { return enabled(id) ? w.systems[id] : 800.0f; };
    auto edge = [&](int id) { return (width(id) - 800.0f) * 0.5f; };
    while (std::getline(script, line)) {
        std::istringstream in(line);
        std::string op; in >> op;
        if (op == "mod") {
            std::string rest; std::getline(in, rest);
            if (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
            dice::hfe::hud::widescreen::configureMod(rest);
            // Mirror the private flag: attach needs vanilla true to observe through enabled().
            // configureMod writes a translation-unit static; refresh through attach on id 1 later is
            // observed by enabled(), but print the process-wide policy by probing a detached scratch.
            std::printf("mod\n");
            continue;
        }
        if (op == "attach") {
            int id; in >> id;
            if (id != 0) {
                // attach uses the internal policy; after attach width is 800 when enabled.
                dice::hfe::hud::widescreen::attach(reinterpret_cast<dice::meme::System*>(static_cast<intptr_t>(id)));
                // The C++ holds a per-system width map; reconstruct from queries only.
                if (dice::hfe::hud::widescreen::enabled(reinterpret_cast<dice::meme::System*>(static_cast<intptr_t>(id))))
                    w.systems[id] = dice::hfe::hud::widescreen::width(reinterpret_cast<dice::meme::System*>(static_cast<intptr_t>(id)));
            }
            print(); continue;
        }
        if (op == "detach") {
            int id; in >> id;
            if (id != 0) {
                dice::hfe::hud::widescreen::detach(reinterpret_cast<dice::meme::System*>(static_cast<intptr_t>(id)));
                w.systems.erase(id);
            }
            print(); continue;
        }
        if (op == "viewport") {
            int id; unsigned pw, ph; in >> id >> pw >> ph;
            if (id != 0 && enabled(id)) {
                dice::hfe::hud::widescreen::updateViewport(reinterpret_cast<dice::meme::System*>(static_cast<intptr_t>(id)), at_bits(pw), at_bits(ph));
                w.systems[id] = dice::hfe::hud::widescreen::width(reinterpret_cast<dice::meme::System*>(static_cast<intptr_t>(id)));
            }
            print(); continue;
        }
        if (op == "query") {
            int id; in >> id;
            auto* s = reinterpret_cast<dice::meme::System*>(static_cast<intptr_t>(id));
            bool e = id != 0 && enabled(id) && dice::hfe::hud::widescreen::enabled(s);
            std::printf("query %d %d %u %u\n", id, e ? 1 : 0, bits(id != 0 && enabled(id) ? dice::hfe::hud::widescreen::width(s) : 800.0f),
                        bits(id != 0 && enabled(id) ? dice::hfe::hud::widescreen::edgeOffset(s) : 0.0f));
            continue;
        }
        if (op == "names") {
            std::string name; in >> name;
            const char* p = dice::hfe::hud::widescreen::parentFor(name);
            std::printf("names %s %s %d\n", name.c_str(), p ? p : "", dice::hfe::hud::widescreen::makeMovable(name) ? 1 : 0);
            continue;
        }
        if (op == "bounds") {
            int id; std::string name; unsigned xb, yb, wb, hb; in >> id >> name >> xb >> yb >> wb >> hb;
            dice::meme::Rect r;
            r.x = at_bits(xb); r.y = at_bits(yb); r.width = at_bits(wb); r.height = at_bits(hb); r.z = 0.0f;
            if (id != 0) dice::hfe::hud::widescreen::adjustBounds(reinterpret_cast<dice::meme::System*>(static_cast<intptr_t>(id)), name.c_str(), r);
            std::printf("bounds %u %u %u %u\n", bits(r.x), bits(r.y), bits(r.width), bits(r.height));
            continue;
        }
        if (op == "policy") {
            // Probe the process-wide vanilla flag without exposing a static: attach id 99 and check enabled.
            auto* scratch = reinterpret_cast<dice::meme::System*>(static_cast<intptr_t>(99));
            dice::hfe::hud::widescreen::attach(scratch);
            std::printf("policy %d\n", dice::hfe::hud::widescreen::enabled(scratch) ? 1 : 0);
            dice::hfe::hud::widescreen::detach(scratch);
            continue;
        }
    }
}

void occupied(const char* path) {
    std::ifstream script(path);
    std::string line;
    RecordingSystem system;
    dice::meme::BfOccupiedVehicleData* data = nullptr;
    dice::meme::BfOccupiedVehicleNode* node = nullptr;
    std::map<int, int> ints;
    std::vector<int> intOrder;
    auto printData = [&]() {
        std::printf("textures");
        for (int i = 0; i < 8; ++i) std::printf(" %d", data ? int(data->m_textures[i]) : -1);
        std::printf("\n");
    };
    while (std::getline(script, line)) {
        std::istringstream in(line);
        std::string op; in >> op;
        if (op == "new") {
            int has_system, has_name, seat, width, height; std::string name;
            in >> has_system >> has_name >> name >> seat >> width >> height;
            delete node; delete data;
            system.loaded.clear(); system.drawn.clear(); ints.clear(); intOrder.clear();
            ints[0] = 0; intOrder.push_back(0);
            // BfOccupiedVehicleData loads through hudManager's system when both exist.
            data = new dice::meme::BfOccupiedVehicleData("OccupiedData");
            for (int i = 0; i < 8; ++i) data->m_textures[i] = has_system ? i + 1 : 0;
            node = new dice::meme::BfOccupiedVehicleNode(has_name ? name.c_str() : nullptr, seat, width, height);
            printData();
            std::printf("node %s %d %u %u\n", node->getName() ? node->getName() : "null", node->m_seat,
                        bits(node->m_width), bits(node->m_height));
            continue;
        }
        if (op == "icon") {
            int pos, icon; in >> pos >> icon;
            bool ok = data->setOccupantIcon(pos, icon);
            int handle = data->getOccupantTexture(nullptr, pos);
            std::printf("icon %d %d %d\n", ok ? 1 : 0, handle, handle);
            continue;
        }
        if (op == "setname") {
            int has; std::string name; in >> has >> name;
            bool ok = node->setName(has ? name.c_str() : nullptr);
            std::printf("setname %d %s\n", ok ? 1 : 0, node->getName() ? node->getName() : "null");
            continue;
        }
        if (op == "setdata") {
            int present; in >> present;
            bool ok = node->setDataForHud(present ? data : nullptr);
            std::printf("setdata %d\n", ok ? 1 : 0);
            continue;
        }
        if (op == "int") {
            int slot, value; in >> slot >> value;
            ints[slot] = value;
            std::printf("int %d\n", ints[slot]);
            continue;
        }
        if (op == "bind") {
            int index, slot, present; in >> index >> slot >> present;
            int* ptr = nullptr;
            if (present) { ints[slot] = ints.count(slot) ? ints[slot] : 0; ptr = &ints[slot]; }
            bool ok = node->setPositionBindingForHud(index, ptr);
            std::printf("bind %d\n", ok ? 1 : 0);
            continue;
        }
        if (op == "paint") {
            unsigned xb, yb, wb, hb, zb; int has_clip;
            in >> xb >> yb >> wb >> hb >> zb >> has_clip;
            dice::meme::Rect bounds; bounds.x = at_bits(xb); bounds.y = at_bits(yb); bounds.width = at_bits(wb);
            bounds.height = at_bits(hb); bounds.z = at_bits(zb);
            dice::meme::Rect clip = bounds;
            unsigned cx=0, cy=0, cw=0, ch=0, cz=0;
            if (has_clip) { in >> cx >> cy >> cw >> ch >> cz; clip.x = at_bits(cx); clip.y = at_bits(cy); clip.width = at_bits(cw); clip.height = at_bits(ch); clip.z = at_bits(cz); }
            system.drawn.clear();
            node->paintSelf(&system, nullptr, &bounds, has_clip ? &clip : nullptr, nullptr);
            std::printf("paint %d %d", int(system.drawn.size()), has_clip);
            for (auto& d : system.drawn) {
                std::printf(" | %d", d.texture);
                for (int i = 0; i < 4; ++i) std::printf(" %u %u %u", bits(d.x[i]), bits(d.y[i]), bits(d.z[i]));
                std::printf(" %u %u %u %u", bits(d.r), bits(d.g), bits(d.b), bits(d.a));
            }
            std::printf(" | clip %d %u %u %u %u %u\n", has_clip ? 1 : 0, has_clip ? bits(clip.x) : 0u,
                        has_clip ? bits(clip.y) : 0u, has_clip ? bits(clip.width) : 0u, has_clip ? bits(clip.height) : 0u,
                        has_clip ? bits(clip.z) : 0u);
            continue;
        }
        if (op == "misc") {
            std::printf("misc %s %s\n",
                        node->getType() ? node->getType()->getName() : "null",
                        data->getType() ? data->getType()->getName() : "null");
            continue;
        }
        if (op == "stream") {
            RecordingStream stream;
            bool ok = node->streamProperties(&system, &stream);
            std::printf("stream %d %s\n", ok ? 1 : 0, stream.visited.c_str());
            continue;
        }
    }
    delete node; delete data;
}
} // namespace
#endif

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
#if !DEDICATED
    if (argc < 2) return 2;
    std::string mode = argv[1];
    if (mode == "colors") { colors(); return 0; }
    if (argc < 3) return 2;
    if (mode == "blink") blink(argv[2]);
    else if (mode == "widescreen") ws(argv[2]);
    else if (mode == "occupied") occupied(argv[2]);
    else return 2;
    return 0;
#else
    return 2;
#endif
}
