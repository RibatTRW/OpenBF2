// Plays a script of calls on the HUD's blink controllers, colour tables, widescreen layout,
// occupied-vehicle data and node, kit selection, ammunition and vehicle display state, and prints
// every field after each call. checks/programs/check_figures plays the same script in Blood and must
// print the same.
//
// Usage: figures <blink|colors|widescreen|occupied|kit|ammo|vehicle> <script>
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
#include <algorithm>
#include <deque>
#include <functional>
#include <list>
#include <memory>
#include <set>
#include <utility>
#include <cwchar>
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
#include "Menu/HudKitSelection.h"
#include "Menu/HudAmmo.h"
#include "Menu/HudVehicleInformation.h"
#include "Game/Objects/Game/Kit.h"
#include "Game/Objects/IAbilityHudComp.h"
#include "External/BFMeme/Pointer.h"
#include "Menu/BF2HudManager.h"
#include "Menu/HudInformationAdapter.h"
#include "Menu/HudQuestionManager.h"
#include "Menu/Bf2MenuMapNode.h"
#include "Game/HudInformationLayer.h"
#include "Core/EventManager.h"
#include "Game/IGameLogic.h"
#include "Game/Objects/IPlayer.h"
#include "Scene/Object/PlayerManager.h"
#endif
#undef private
#undef protected
#define protected public
static void setKitAbility(dice::hfe::world::Kit* kit, dice::hfe::world::IAbilityHudComp* ability) {
    kit->m_abilityHudComponent = ability;
}
#undef protected
using namespace dice::hfe::hud;
#if !DEDICATED
namespace dice { namespace hfe { namespace hud { class BF2HudManager; } } }
namespace dice { namespace hfe {
hud::BF2HudManager* hudManager = nullptr;
EventManager* eventManager = nullptr;
IGameLogic* gameLogic = nullptr;
IBase* g_hudInformationLayer = nullptr;
namespace world { PlayerManager* playerManager = nullptr; }
}}
namespace dice { namespace meme { TransformBoundsFilter transformBoundsFilter = nullptr; } }
static std::string g_kit_trace;
static bool g_ammo_positioned = false;
static unsigned g_ammo_pointer_x = 0, g_ammo_pointer_y = 0;
static std::string g_ammo_trace;
static std::string g_vehicle_trace;
namespace dice { namespace meme {
bool positionPointer(System*, Pointer*, float x, float y) {
    g_ammo_positioned = true;
    std::memcpy(&g_ammo_pointer_x, &x, 4);
    std::memcpy(&g_ammo_pointer_y, &y, 4);
    g_ammo_trace += 'P';
    return true;
}
} }
[[noreturn]] static void fixtureUnsupported(const char* name)
{
    std::fprintf(stderr, "[FRAGMENT] unsupported %s\n", name);
    std::abort();
}
#include "../../../Code/Tests/hud_kit_observers.h"
namespace dice { namespace hfe {
EventManager::EventManager() {}
EventManager::~EventManager() {}
HudInformationLayer::HudInformationLayer() {}
HudInformationLayer::~HudInformationLayer() {}
namespace world {
IPlayer::IPlayer() {}
IPlayer::~IPlayer() {}
PlayerManager::PlayerManager() {}
PlayerManager::~PlayerManager() {}
}
namespace hud {
HudInformationAdapter::HudInformationAdapter() {}
HudInformationAdapter::~HudInformationAdapter() {}
bool HudInformationAdapter::setSelectedKit(int kit)
{
    bool result = true;
    for (int i = 0; i <= 7; ++i) {
        result = setBool("PlayerKitIcon" + std::to_string(i) + "SelectShow", i == kit);
        if (!result) break;
    }
    return result;
}
void HudInformationAdapter::setSelectedTeam(int team)
{
    setBool("Team1Selected", team == 1);
    setBool("Team2Selected", team == 2);
}
void HudInformationAdapter::setTeam(int team) { g_kit_trace += "T(" + std::to_string(team) + ")"; }
BF2HudManager::BF2HudManager() {}
BF2HudManager::~BF2HudManager() {}
}
}
}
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
    bool streamInt(int* value, const char* label) override {
        visited += "i:" + std::string(label ? label : "") + "=" + std::to_string(*value) + ";"; return true;
    }
    bool streamBool(bool* value, const char* label) override {
        visited += "b:" + std::string(label ? label : "") + "=" + (*value ? "1" : "0") + ";"; return true;
    }
    bool streamData(dice::meme::System*, dice::meme::Data*& data, const char* label, dice::meme::TypeDescriptor*) override {
        visited += "d:" + std::string(label ? label : "") + "=" + (data ? data->getName() : "null") + ";";
        return true;
    }
    bool streamNode0x88(dice::meme::System*, dice::meme::Node*& node, const char* label, dice::meme::TypeDescriptor*) override {
        visited += "n:" + std::string(label ? label : "") + "=" + (node ? "set" : "null") + ";";
        return true;
    }
};
struct OccupiedHud : BF2HudManager {
    dice::meme::System* system = nullptr;
    dice::hfe::menu::Ref2System* getSystem() override { return reinterpret_cast<dice::hfe::menu::Ref2System*>(system); }
};

void blink(const char* path) {
    std::ifstream script(path);
    std::string line;
    struct Entry { char kind; HudBlinker* base; HudBlinker* derived; };
    std::vector<Entry*> all;
    std::vector<int> ints;
    HudBlinkManager* manager = new HudBlinkManager;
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
            delete manager;
            manager = new HudBlinkManager;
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
                manager->add(all.back()->base);
            } else {
                int has_src, has_out, adaptive; unsigned sb, maxb, minb, perb, otherb;
                in >> has_src >> has_out >> maxb >> minb >> perb >> otherb >> adaptive;
                float* src = has_src ? new float(0.0f) : nullptr;
                bool* out = has_out ? new bool(false) : nullptr;
                HudBlinker* b;
                if (op == "n") b = new HudBlinker(src, out, at_bits(maxb), at_bits(minb), at_bits(perb), at_bits(otherb), adaptive != 0);
                else b = new HudHighBlinker(src, out, at_bits(maxb), at_bits(minb), at_bits(perb), at_bits(otherb), adaptive != 0);
                all.push_back(new Entry{op == "n" ? 'n' : 'h', b, b});
                manager->add(all.back()->base);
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
            manager->update(at_bits(dt));
            print(); continue;
        }
        if (op == "flush") { std::printf("flush\n"); continue; }
    }
    delete manager;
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
            // configureMod writes the process-wide policy; the policy command observes it later
            // by attaching and detaching a scratch system.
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
    OccupiedHud hud;
    dice::hfe::hudManager = &hud;
    dice::meme::BfOccupiedVehicleData* data = nullptr;
    dice::meme::BfOccupiedVehicleNode* node = nullptr;
    std::map<int, int> ints;
    std::vector<int> intOrder;
    auto printData = [&]() {
        std::printf("textures");
        for (int i = 0; i < 8; ++i) std::printf(" %d", data ? int(data->m_textures[i]) : -1);
        std::printf(" | loaded");
        if (system.loaded.empty()) std::printf(" -");
        for (auto& p : system.loaded) std::printf(" %s", p.c_str());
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
            hud.system = has_system ? &system : nullptr;
            data = new dice::meme::BfOccupiedVehicleData("OccupiedData");
            node = new dice::meme::BfOccupiedVehicleNode(has_name ? name.c_str() : nullptr, seat, width, height);
            printData();
            std::printf("node %s %d %u %u\n", node->getName() ? node->getName() : "null", node->m_seat,
                        bits(node->m_width), bits(node->m_height));
            continue;
        }
        if (op == "debug") {
            int v; in >> v; node->m_drawDebugPicture = v != 0;
            std::printf("debug %d\n", v);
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
    dice::hfe::hudManager = nullptr;
}
using namespace dice::hfe;
using namespace dice::hfe::hud;
namespace world = dice::hfe::world;
struct KitPlayers : world::PlayerManager {
    world::IPlayer* result = nullptr;
    int calls = 0;
    world::IPlayer* getLocalHumanPlayer() override { g_kit_trace += 'P'; ++calls; return result; }
};
struct KitLogic : LogicBoundary {
    int request_kind = 0, request_kit = 0, request_unlock = 0, request_team = 0;
    void suicide() override { g_kit_trace += 'X'; }
    bool selectKitAndUnlockLevel(world::IPlayer*, int kit, int unlock) override {
        g_kit_trace += 'G'; request_kind = 1; request_kit = kit; request_unlock = unlock; return false;
    }
    bool selectTeam(world::IPlayer*, int team) override {
        g_kit_trace += 'R'; request_kind = 2; request_team = team; return false;
    }
    int getGameStatus() override { return 4; }
};
struct KitPlayer : world::PlayerBoundary {
    bool alive = false, leader = false, unlocked = false;
    int kit = 2, chosen = 0, squad = 0, team = 1;
    std::map<std::pair<int, int>, int> chosen_by;
    std::map<std::pair<int, int>, bool> unlocked_by;
    bool getIsAlive() const override { g_kit_trace += 'A'; return alive; }
    bool getIsSquadLeader() const override { g_kit_trace += 'L'; return leader; }
    int getKit() const override { g_kit_trace += 'K'; return kit; }
    int getTeam() const override { g_kit_trace += 'T'; return team; }
    int getSquadId() const override { g_kit_trace += 'S'; return squad; }
    int getChosenUnlockLevel(int k, int t) const override {
        g_kit_trace += "C(" + std::to_string(k) + "," + std::to_string(t) + ")";
        auto it = chosen_by.find({k, t});
        return it == chosen_by.end() ? chosen : it->second;
    }
    bool isUnlocked(int k, int t, int level) override {
        g_kit_trace += "U(" + std::to_string(k) + "," + std::to_string(t) + "," + std::to_string(level) + ")";
        auto it = unlocked_by.find({k, t});
        return it == unlocked_by.end() ? unlocked : it->second;
    }
    void setChosenUnlockLevel(int k, int t, int next) override {
        g_kit_trace += "W(" + std::to_string(k) + "," + std::to_string(t) + "," + std::to_string(next) + ")";
        chosen_by[{k, t}] = next;
    }
};
struct KitAdapter : HudInformationAdapter {
    bool spawn_show = false;
    int writes = 0;
    int refuse_at = -1;
    bool setBool(std::string key, bool value) override {
        bool refuse = writes == refuse_at;
        ++writes;
        g_kit_trace += "B(" + key + "," + (value ? "1" : "0") + ")";
        return !refuse;
    }
    bool getBool(std::string key) override { g_kit_trace += "b(" + key + ")"; return spawn_show; }
};
struct KitInformation : HudInformationLayer {
    int updated_team = -1;
    std::string death;
    void updateKits(int team) override { g_kit_trace += 'I'; updated_team = team; }
    void setDeathMessage(std::wstring text) override {
        g_kit_trace += 'D';
        death.assign(text.begin(), text.end());
    }
};
struct KitHud : BF2HudManager {
    int mode = 0, last_mode = -1, help = -1;
    bool last_save = false;
    std::string localized_key;
    KitAdapter* adapter = nullptr;
    HudMap* map = nullptr;
    int getMode() override { return mode; }
    void setMode(int m, bool save) override { g_kit_trace += 'M'; last_mode = m; last_save = save; }
    HudQuestionManager* getQuestionManager() override { g_kit_trace += '?'; return nullptr; }
    void leaveSquad() override { g_kit_trace += 'Q'; }
    void disableVOHelpMessage(int id) override { g_kit_trace += 'V'; help = id; }
    std::wstring getLocalizedString(std::string key) override {
        g_kit_trace += 'N'; localized_key = key;
        return std::wstring(key.begin(), key.end());
    }
    HudInformationAdapter* getInformationAdapter() override { return adapter; }
    HudMap* getMap() override { return map; }
};
struct KitEvents : EventManager {
    int category = -1, id = -1;
    bool data_null = false;
    unsigned int postEvent(EventCategory c, unsigned int i, void* data, float) override {
        g_kit_trace += 'E'; category = int(c); id = int(i); data_null = data == nullptr; return 0;
    }
};

void kit(const char* path) {
    std::ifstream script(path);
    std::string line;
    KitPlayers players;
    KitPlayer player;
    KitLogic logic;
    KitAdapter adapter;
    KitInformation information;
    KitHud hud;
    KitEvents events;
    world::playerManager = &players;
    gameLogic = &logic;
    hudManager = &hud;
    g_hudInformationLayer = &information;
    eventManager = &events;
    hud.adapter = &adapter;
    std::vector<unsigned char> mapStorage(sizeof(dice::meme::Bf2MenuMapNode), 0);
    hud.map = reinterpret_cast<HudMap*>(mapStorage.data());
    HudKitSelection* sel = new HudKitSelection();
    auto resetWorld = [&]() {
        players.result = nullptr;
        player.alive = false; player.leader = false; player.kit = 2; player.team = 1;
        player.squad = 0; player.chosen = 0; player.unlocked = false;
        player.chosen_by.clear(); player.unlocked_by.clear();
        logic.request_kind = 0; logic.request_kit = 0; logic.request_unlock = 0; logic.request_team = 0;
        adapter.spawn_show = false; adapter.writes = 0; adapter.refuse_at = -1;
        information.updated_team = -1; information.death.clear();
        hud.mode = 0; hud.last_mode = -1; hud.last_save = false; hud.help = -1; hud.localized_key.clear();
        events.category = -1; events.id = -1; events.data_null = false;
        std::memset(mapStorage.data(), 0, mapStorage.size());
        g_kit_trace.clear();
    };
    auto print = [&]() {
        int map_spawn = hud.map ? hud.map->m_spawnGroup : -1;
        std::printf("kitstate %d %d %d %d %d %d %d %d %d %d | %s | mode %d %d help %d updated %d death %s loc %s req %d %d %d %d ev %d %d %d writes %d map %d\n",
            sel->m_pendingTeam, sel->m_teamChangePending ? 1 : 0, sel->m_field005 ? 1 : 0,
            sel->m_selectedTeam, sel->m_selectedKit[0], sel->m_selectedKit[1], sel->m_selectedKit[2],
            sel->m_selectedSpawnGroup[0], sel->m_selectedSpawnGroup[1], sel->m_selectedSpawnGroup[2],
            g_kit_trace.c_str(), hud.last_mode, hud.last_save ? 1 : 0, hud.help,
            information.updated_team, information.death.empty() ? "-" : information.death.c_str(),
            hud.localized_key.empty() ? "-" : hud.localized_key.c_str(),
            logic.request_kind, logic.request_kit, logic.request_unlock, logic.request_team,
            events.category, events.id, events.data_null ? 1 : 0, adapter.writes, map_spawn);
    };
    while (std::getline(script, line)) {
        std::istringstream in(line);
        std::string op; in >> op;
        if (op == "new") {
            delete sel; sel = new HudKitSelection(); resetWorld();
        } else if (op == "world") {
            int has, alive, leader, kitv, team, squad, chosen, unlocked, mode, spawnshow;
            in >> has >> alive >> leader >> kitv >> team >> squad >> chosen >> unlocked >> mode >> spawnshow;
            players.result = has ? &player : nullptr;
            player.alive = alive != 0; player.leader = leader != 0; player.kit = kitv;
            player.team = team; player.squad = squad; player.chosen = chosen;
            player.chosen_by.clear(); player.unlocked_by.clear();
            player.unlocked = unlocked != 0; hud.mode = mode; adapter.spawn_show = spawnshow != 0;
        } else if (op == "refuse") { int at; in >> at; adapter.refuse_at = at; }
        else if (op == "reset") sel->reset();
        else if (op == "suicide") sel->suicide();
        else if (op == "setspawn") { int g; in >> g; sel->setSpawnGroup(g); }
        else if (op == "selectkit") { int k; in >> k; sel->selectKit(k); }
        else if (op == "show") { int v; in >> v; sel->showSpawnMenu(v != 0); }
        else if (op == "cycle") { int k; in >> k; sel->cycleUnlock(k); }
        else if (op == "setdisp") { int t; in >> t; sel->setDisplayedTeam(t); }
        else if (op == "selectteam") { int t; in >> t; sel->selectTeam(t); }
        print();
    }
    delete sel;
}

struct AmmoHud : BF2HudManager {
    int mode = 0;
    bool ptr = false, unk1e8 = false;
    int enable_mode = -1;
    std::string trace;
    int getMode() override { return mode; }
    bool isPointerEnabled() override { return ptr; }
    void enablePointer(std::intptr_t, int m) override { ptr = true; enable_mode = m; g_ammo_trace += 'E'; }
    void disablePointer() override { ptr = false; g_ammo_trace += 'D'; }
    bool unknown1E8() override { return unk1e8; }
};
struct AmmoEvents : EventManager {
    bool registerEventHandler(EventCategory, IEventListener*, int) override { return true; }
    bool unregisterEventHandler(EventCategory, IEventListener*) override { return true; }
};

void ammo(const char* path) {
    std::ifstream script(path);
    std::string line;
    RecordingSystem system;
    AmmoHud hud;
    AmmoEvents events;
    KitPlayers players;
    KitPlayer player;
    world::playerManager = &players;
    hudManager = &hud;
    eventManager = &events;
    HudAmmo* a = nullptr;
    auto reset = [&]() {
        delete a;
        system.loaded.clear();
        g_ammo_positioned = false;
        g_ammo_pointer_x = 0; g_ammo_pointer_y = 0;
        g_kit_trace.clear();
        g_ammo_trace.clear();
        hud.mode = 24; hud.ptr = false; hud.unk1e8 = false; hud.enable_mode = -1;
        players.result = nullptr; player.alive = false;
        a = new HudAmmo(&system);
    };
    auto txt = [](const std::string& v) { return v.empty() ? std::string("-") : v; };
    auto print = [&]() {
        std::string loaded = system.loaded.empty() ? "-" : txt(system.loaded.back());
        std::printf("ammo f010=%s f014=%s f018=%d f01c=%s f020=%s f02c=%s f090=%s f094=%s f0a0=%d f0a4=%d"
            " f0ac=%d f0ad=%d f0ae=%d f0af=%d f0b0=%d f0e8=%d f0e9=%d f0ea=%d f0eb=%d f0f8=%s"
            " f131=%d f132=%d f133=%d f134=%d f13a=%d f13b=%d f13c=%d f13d=%d f13e=%d"
            " f148=%s f164=%s f18c=%d f1a0=%s f1a4=%s | ptr=%d loaded=%s pos=%d px=%u py=%u emode=%d trace=%s\n",
            sb(a->m_field010).c_str(), sb(a->m_field014).c_str(), a->m_field018 ? 1 : 0,
            sb(a->m_field01c).c_str(), sb(a->m_field020).c_str(), sb(a->m_field02c).c_str(),
            sb(a->m_field090).c_str(), sb(a->m_field094).c_str(), a->m_field0a0, a->m_field0a4 ? 1 : 0,
            a->m_field0ac ? 1 : 0, a->m_field0ad ? 1 : 0, a->m_field0ae ? 1 : 0, a->m_field0af ? 1 : 0,
            a->m_field0b0 ? 1 : 0, a->m_field0e8 ? 1 : 0, a->m_field0e9 ? 1 : 0, a->m_field0ea ? 1 : 0,
            a->m_field0eb ? 1 : 0, sb(a->m_field0f8).c_str(),
            a->m_field131 ? 1 : 0, a->m_field132 ? 1 : 0, a->m_field133 ? 1 : 0, a->m_field134 ? 1 : 0,
            a->m_field13a ? 1 : 0, a->m_field13b ? 1 : 0, a->m_field13c ? 1 : 0, a->m_field13d ? 1 : 0,
            a->m_field13e ? 1 : 0, txt(a->m_field148).c_str(), txt(a->m_field164).c_str(),
            a->m_field18c ? 1 : 0, txt(a->m_field1a0).c_str(), txt(a->m_field1a4).c_str(),
            hud.ptr ? 1 : 0, loaded.c_str(), g_ammo_positioned ? 1 : 0,
            g_ammo_pointer_x, g_ammo_pointer_y, hud.enable_mode,
            g_ammo_trace.empty() ? "-" : g_ammo_trace.c_str());
    };
    while (std::getline(script, line)) {
        std::istringstream in(line);
        std::string op; in >> op;
        if (op == "new") { reset(); }
        else if (op == "world") {
            int has, alive, mode, ptr, unk;
            in >> has >> alive >> mode >> ptr >> unk;
            players.result = has ? &player : nullptr;
            player.alive = alive != 0;
            hud.mode = mode; hud.ptr = ptr != 0; hud.unk1e8 = unk != 0;
        }
        else if (op == "a4") { int v; in >> v; a->m_field0a4 = v != 0; }
        else if (op == "f018") { int v; in >> v; a->m_field018 = v != 0; }
        else if (op == "f13a") { int v; in >> v; a->m_field13a = v != 0; }
        else if (op == "f20") { unsigned u; in >> u; a->m_field020 = at_bits(u); }
        else if (op == "firerate") { int v; in >> v; std::string r = a->getFireRateIconPath(v); a->updateString(&a->m_field1a4, r.c_str()); }
        else if (op == "pclips") { int v; in >> v; a->updatePrimaryClips(v); }
        else if (op == "sclips") { int v; in >> v; a->updateSecondaryClips(v); }
        else if (op == "setmode") { int v; in >> v; a->setHudMode(v); }
        else if (op == "hide") { int v; in >> v; a->hide(v != 0); }
        else if (op == "pointer") { int v; in >> v; a->updatePointer(v != 0); }
        else if (op == "sync") { a->syncHudMode(); }
        print();
    }
    delete a;
}

struct VehicleAbility : world::IAbilityHudComp {
    bool heal_active = false, repair_active = false, ammo_active = false;
    bool heal_sound = false, repair_sound = false, ammo_sound = false;
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 0; }
    void* queryInterface(unsigned) const override { return nullptr; }
    void setObject(world::IObject*) override {}
    world::IObject* getObject() const override { return nullptr; }
    world::AbilityHudInfo* getHudInfo() override { return nullptr; }
    void setHealingActive(bool) override {}
    void setRepairingActive(bool) override {}
    void setAmmoActive(bool) override {}
    void setGetHealActive(bool v) override { g_vehicle_trace += 'h'; heal_active = v; }
    void setGetRepairActive(bool v) override { g_vehicle_trace += 'r'; repair_active = v; }
    void setGetAmmoActive(bool v) override { g_vehicle_trace += 'a'; ammo_active = v; }
    bool isPlayingHealSound() const override { g_vehicle_trace += 'H'; return heal_sound; }
    bool isPlayingRepairSound() const override { g_vehicle_trace += 'R'; return repair_sound; }
    bool isPlayingAmmoSound() const override { g_vehicle_trace += 'M'; return ammo_sound; }
    void forceStopAllSound() override {}
};
struct VehicleAdapter : HudInformationAdapter {
    bool mine_value = false, mine_set = false;
    std::string mine_key;
    bool setBool(std::string key, bool value) override {
        g_vehicle_trace += 'B'; mine_key = key; mine_value = value; mine_set = true; return true;
    }
};
struct VehicleHud : BF2HudManager {
    VehicleAdapter* adapter = nullptr;
    world::Kit* kit = nullptr;
    world::Kit* getPlayerKit(world::IPlayer*) override { g_vehicle_trace += 'K'; return kit; }
    HudInformationAdapter* getInformationAdapter() override { return adapter; }
};
struct VehiclePlayers : world::PlayerManager {
    world::IPlayer* result = nullptr;
    world::IPlayer* getLocalHumanPlayer() override { g_vehicle_trace += 'P'; return result; }
};
struct VehicleLogic : LogicBoundary {
    int status = 4;
    void suicide() override {}
    bool selectKitAndUnlockLevel(world::IPlayer*, int, int) override { return false; }
    bool selectTeam(world::IPlayer*, int) override { return false; }
    int getGameStatus() override { return status; }
};

void vehicle(const char* path) {
    std::ifstream script(path);
    std::string line;
    VehiclePlayers players;
    KitPlayer player;
    VehicleLogic logic;
    VehicleAdapter adapter;
    VehicleAbility ability;
    VehicleHud hud;
    AmmoEvents events;
    world::playerManager = &players;
    gameLogic = &logic;
    hudManager = &hud;
    eventManager = &events;
    hud.adapter = &adapter;
    std::vector<unsigned char> kitStorage(sizeof(world::Kit), 0);
    world::Kit* kit = reinterpret_cast<world::Kit*>(kitStorage.data());
    setKitAbility(kit, nullptr);
    hud.kit = kit;
    HudVehicleInformation* v = new HudVehicleInformation;
    auto resetWorld = [&]() {
        players.result = nullptr; logic.status = 4; hud.kit = nullptr;
        setKitAbility(kit, nullptr);
        ability.heal_active = ability.repair_active = ability.ammo_active = false;
        ability.heal_sound = ability.repair_sound = ability.ammo_sound = false;
        adapter.mine_value = false; adapter.mine_set = false; adapter.mine_key.clear();
        g_vehicle_trace.clear();
    };
    auto print = [&]() {
        std::string warns;
        for (int w : v->m_warningSources) warns += (warns.empty() ? "" : ",") + std::to_string(w);
        if (warns.empty()) warns = "-";
        std::printf("vehicle gui=%d a4=%d f170=%d f294=%d killed=%d health=%s armor=%s pass=%d turret=%d para=%d f020=%d f01c=%s f018=%s | close=%d%d%d | active=%d%d%d | warnings=%zu:%s | adapter=%d:%d:%s | trace=%s\n",
            v->getGuiIndex(), v->m_field0a4, v->m_field170, v->m_field294 ? 1 : 0, v->m_killedState ? 1 : 0,
            sb(v->m_playerHealth).c_str(), sb(v->m_vehicleArmor).c_str(), v->m_vehiclePassengersShow ? 1 : 0,
            v->m_turretIconShow ? 1 : 0, v->m_usingParachute ? 1 : 0, v->m_field020 ? 1 : 0,
            sb(v->m_field01c).c_str(), sb(v->m_field018).c_str(),
            v->m_closeToMedic ? 1 : 0, v->m_closeToRepair ? 1 : 0, v->m_closeToAmmo ? 1 : 0,
            ability.heal_active ? 1 : 0, ability.repair_active ? 1 : 0, ability.ammo_active ? 1 : 0,
            v->m_warningSources.size(), warns.c_str(),
            adapter.mine_set ? 1 : 0, adapter.mine_value ? 1 : 0,
            adapter.mine_key.empty() ? "-" : adapter.mine_key.c_str(),
            g_vehicle_trace.empty() ? "-" : g_vehicle_trace.c_str());
    };
    while (std::getline(script, line)) {
        std::istringstream in(line);
        std::string op; in >> op;
        g_vehicle_trace.clear();
        if (op == "new") {
            delete v;
            v = new HudVehicleInformation;
            resetWorld();
        } else if (op == "world") {
            int has, status, kitp, abp, hs, rs, as;
            in >> has >> status >> kitp >> abp >> hs >> rs >> as;
            players.result = has ? reinterpret_cast<world::IPlayer*>(&player) : nullptr;
            logic.status = status;
            hud.kit = kitp ? kit : nullptr;
            setKitAbility(kit, abp ? static_cast<world::IAbilityHudComp*>(&ability) : nullptr);
            ability.heal_sound = hs != 0; ability.repair_sound = rs != 0; ability.ammo_sound = as != 0;
        } else if (op == "warn") {
            int id; in >> id; v->m_warningSources.insert(id);
        } else if (op == "clear") v->clear();
        else if (op == "reset") { int k; in >> k; v->reset(k != 0); }
        else if (op == "medic") { int c; in >> c; v->setCloseToMedic(c != 0); }
        else if (op == "repair") { int c; in >> c; v->setCloseToRepair(c != 0); }
        else if (op == "ammo") { int c; in >> c; v->setCloseToAmmo(c != 0); }
        else if (op == "gui") { (void)v->getGuiIndex(); }
        else if (op == "set") {
            std::string name; unsigned u; in >> name >> u;
            if (name == "f170") v->m_field170 = int(u);
            else if (name == "f294") v->m_field294 = u != 0;
            else if (name == "gui") v->m_guiIndex = int(u);
            else if (name == "a4") v->m_field0a4 = int(u);
            else if (name == "pass") v->m_vehiclePassengersShow = u != 0;
            else if (name == "turret") v->m_turretIconShow = u != 0;
            else if (name == "para") v->m_usingParachute = u != 0;
            else if (name == "f020") v->m_field020 = u != 0;
            else if (name == "f01c") v->m_field01c = at_bits(u);
            else if (name == "f018") v->m_field018 = at_bits(u);
            else if (name == "health") v->m_playerHealth = at_bits(u);
            else if (name == "armor") v->m_vehicleArmor = at_bits(u);
        }
        print();
    }
    delete v;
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
    else if (mode == "kit") kit(argv[2]);
    else if (mode == "ammo") ammo(argv[2]);
    else if (mode == "vehicle") vehicle(argv[2]);
    else return 2;
    return 0;
#else
    return 2;
#endif
}
