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
#include <new>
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
#include "Game/Objects/Game/KitTemplate.h"
#include "Game/Objects/Game/Soldier.h"
#include "Game/Objects/Game/RotationalBundle.h"
#include "Game/Objects/RotationalBundleTemplate.h"
#include "Game/Objects/GenericFireArmTemplate.h"
#include "Game/Objects/IAbilityHudComp.h"
#include "Game/Objects/ICameraObject.h"
#include "Game/Objects/IObjectTemplate.h"
#include "Game/Objects/ObjectLayoutAccess.h"
#include "Game/Objects/IVehicleHudComp.h"
#include "Game/Objects/IWeaponHudComp.h"
#include "Game/Objects/VehicleHudCompTemplate.h"
#include "Game/Objects/WeaponHudCompTemplate.h"
#include "Game/Objects/WarningHudCompTemplate.h"
#include "Game/Objects/IObjectComponent.h"
#include "Game/Objects/GameLogicComp/IArmorGLComp.h"
#include "Scene/Object/ObjectTypes/Game/IPlayerControlObject.h"
#include "Physics/IPhysicsNode.h"
#include "Physics/HeightmapCluster.h"
#include "Math/Mat4.h"
#include "Core/Ids.h"
#include "Core/System.h"
#include "Game/IGame.h"
#include "External/BFMeme/Pointer.h"
#include "Menu/BF2HudManager.h"
#include "Menu/HudMessages.h"
#include "Menu/HudInformationAdapter.h"
#include "Menu/HudQuestionManager.h"
#include "Menu/Bf2MenuMapNode.h"
#include "Core/ClassManager.h"
#include "Game/GameLogic/SquadManager/ISquadManager.h"
#include "Game/Objects/IPostProcessComp.h"
#include "Game/HudInformationLayer.h"
#include "Core/EventManager.h"
#include "Game/IGameLogic.h"
#include "Game/Objects/IPlayer.h"
#include "Scene/Object/PlayerManager.h"
#endif
#undef private
#undef protected
#define private public
#define protected public
static void setKitAbility(dice::hfe::world::Kit* kit, dice::hfe::world::IAbilityHudComp* ability) {
    kit->m_abilityHudComponent = ability;
}
static void setKitVehicleHud(dice::hfe::world::Kit* kit, dice::hfe::world::IObjectComponent* hud) {
    kit->m_vehicleHudComponent = hud;
}
static void setKitAbilityGL(dice::hfe::world::Kit* kit, dice::hfe::world::IObjectComponent* ability) {
    kit->m_abilityGLComponent = ability;
}
static void object_zero(dice::hfe::world::IObject* o) { std::memset(static_cast<void*>(o), 0, sizeof(dice::hfe::world::IObject)); }
static void object_vtable(dice::hfe::world::IObject* o, void** table) { *reinterpret_cast<void***>(o) = table; }
static void object_template(dice::hfe::world::IObject* o, const dice::hfe::world::IObjectTemplate* t) { o->m_template = t; }
static void object_parent(dice::hfe::world::IObject* o, dice::hfe::world::IObject* p) { o->m_parent = p; }
static void object_child(dice::hfe::world::IObject* o, dice::hfe::world::IObject* c) { o->m_child = c; }
static void object_sibling(dice::hfe::world::IObject* o, dice::hfe::world::IObject* s) { o->m_sibling = s; }
static void object_flags(dice::hfe::world::IObject* o, unsigned int f) { o->m_flags = f; }
static void object_armor(dice::hfe::world::IObject* o, void* a) { o->m_armorComponent = static_cast<dice::hfe::world::IObjectComponent*>(a); }
static void object_physics(dice::hfe::world::IObject* o, void* p) { o->m_physicsNode = p; }
static void object_vehicle_hud(dice::hfe::world::IObject* o, void* c) { o->m_vehicleHudComponent = static_cast<dice::hfe::world::IObjectComponent*>(c); }
static void object_weapon_hud(dice::hfe::world::IObject* o, void* c) { o->m_weaponHudComponent = static_cast<dice::hfe::world::IObjectComponent*>(c); }
static void object_warning_hud(dice::hfe::world::IObject* o, void* c) { o->m_warningHudComponent = static_cast<dice::hfe::world::IObjectComponent*>(c); }
static void* object_child_value(const dice::hfe::world::IObject* o) { return o->m_child; }
static void setBundleTemplateMaxRotation(dice::hfe::world::RotationalBundleTemplate* t, float x) { t->m_maxRotation.x = x; }
static void setWeaponTemplateFields(dice::hfe::world::GenericFireArmTemplate* t, int can, int cannot, float timer, float cross) {
    t->m_canFireGuiIndex = can; t->m_cannotFireGuiIndex = cannot; t->m_cannotFireTimer = timer; t->m_crosshairFireTime = cross;
}
#undef protected
#undef private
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
static std::string* g_player_trace = &g_kit_trace;
static bool g_ammo_positioned = false;
static std::string g_ammo_trace;
static std::string g_vehicle_trace;
namespace dice { namespace hfe { namespace WorldPref { unsigned int mTickCount = 0; int getTickCount() { return (int)mTickCount; } } } }
namespace dice { namespace meme { bool positionPointer(System*, Pointer*, float, float) { g_ammo_positioned = true; g_ammo_trace += 'P'; return true; }
int& Bf2MenuMapNode::savedZoomSlot(int type) { return reinterpret_cast<int*>(m_field69c)[type]; } } }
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
        result = setBool("", i == kit);
        if (!result) break;
    }
    return result;
}
void HudInformationAdapter::setSelectedTeam(int team)
{
    setBool("", team == 1);
    setBool("", team == 2);
}
void HudInformationAdapter::setTeam(int) { g_kit_trace += 'T'; }
BF2HudManager::BF2HudManager() {}
BF2HudManager::~BF2HudManager() {}
void BF2HudManager::selectBoolColor(bool value, bool comparison,
    float& r, float& g, float& b, float& a,
    float unequalR, float unequalG, float unequalB, float unequalA,
    float equalR, float equalG, float equalB, float equalA)
{
    g_vehicle_trace += 'c';
    if (value == comparison) { r = equalR; g = equalG; b = equalB; a = equalA; }
    else { r = unequalR; g = unequalG; b = unequalB; a = unequalA; }
}
void BF2HudManager::selectFloatColor(float value, float comparison,
    float& r, float& g, float& b, float& a,
    float otherR, float otherG, float otherB, float otherA,
    float lessR, float lessG, float lessB, float lessA)
{
    g_vehicle_trace += 'C';
    if (!(value < comparison)) { r = otherR; g = otherG; b = otherB; a = otherA; }
    else { r = lessR; g = lessG; b = lessB; a = lessA; }
}
}
}
}
#endif
static unsigned bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }
static float at_bits(unsigned u) { float f; std::memcpy(&f, &u, 4); return f; }
static std::string sb(float f) { char b[32]; std::snprintf(b, sizeof b, "%u", bits(f)); return b; }
static std::string ctxt(const char* p) { return (p && *p) ? std::string(p) : std::string("-"); }
static std::string wtxt(const wchar_t* p) {
    if (!p || !*p) return "-";
    std::string s;
    for (; *p; ++p) s += (char)*p;
    return s;
}

namespace dice { namespace hfe { namespace world {
IBase* heightmapCluster = nullptr;
IObject* getRootParent(const IObject* object)
{
    IObject* node = const_cast<IObject*>(object);
    if (!node) return nullptr;
    while (object_detail::LayoutAccess::parent(node)) node = object_detail::LayoutAccess::parent(node);
    return node;
}
IObject* internalFindFirstChildOfCID(IObject* object, unsigned int firstCid, unsigned int secondCid)
{
    for (IObject* n = object; n; n = object_detail::LayoutAccess::sibling(n)) {
        const IObjectTemplate* t = n->getTemplate();
        if (t && (t->getClassID() == firstCid || t->getClassID() == secondCid)) return n;
    }
    for (IObject* n = object; n; n = object_detail::LayoutAccess::sibling(n)) {
        IObject* found = internalFindFirstChildOfCID(n->getChild(), firstCid, secondCid);
        if (found) return found;
    }
    return nullptr;
}
} } }

#if !DEDICATED
namespace dice { namespace hfe { namespace hud {
void HudInformationAdapter::setCloseToMine(bool close) { setBool("CloseToMine", close); }
} } }

namespace dice { namespace hfe {
ClassManager* classManager = nullptr;
IBase* squadManager = nullptr;
IGame* game = nullptr;
} }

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
    bool commander = false, mandown = false, gasmask = false, free_camera = false, overhead_cam = false;
    int id = 1;
    float nv_power = 1.0f, crosshair_fade = 0.0f;
    unsigned heal_tick = 0, ammo_tick = 0;
    bool giving_ability = false, repairing = false, giving_replenish = false;
    world::IObject* vehicle = nullptr;
    world::IObject* default_vehicle = nullptr;
    world::ICameraObject* camera = nullptr;
    std::string name = "player";
    bool getIsAlive() const override { *g_player_trace += 'A'; return alive; }
    bool getIsSquadLeader() const override { *g_player_trace += 'L'; return leader; }
    int getKit() const override { *g_player_trace += 'K'; return kit; }
    int getTeam() const override { *g_player_trace += 'T'; return team; }
    int getSquadId() const override { *g_player_trace += 'S'; return squad; }
    int getChosenUnlockLevel(int, int) const override { *g_player_trace += 'C'; return chosen; }
    bool isUnlocked(int, int, int) override { *g_player_trace += 'U'; return unlocked; }
    void setChosenUnlockLevel(int, int, int next) override { *g_player_trace += 'W'; chosen = next; }
    world::ICameraObject* getCamera() const override { *g_player_trace += 'c'; return camera; }
    world::IObject* getVehicle() const override { *g_player_trace += 'v'; return vehicle; }
    world::IObject* getDefaultVehicle() override { *g_player_trace += 'd'; return default_vehicle; }
    int getId() const override { *g_player_trace += 'I'; return id; }
    const std::string& getName() const override { *g_player_trace += 'N'; return name; }
    bool getIsCommander() const override { *g_player_trace += 'M'; return commander; }
    bool getIsManDown() override { *g_player_trace += 'D'; return mandown; }
    bool getIsGasMaskOn() const override { *g_player_trace += 'G'; return gasmask; }
    float getNormalizedNightVisionPower() override { *g_player_trace += 'n'; return nv_power; }
    float getCrossHairFadeValue() const override { *g_player_trace += 'h'; return crosshair_fade; }
    bool getFreeCameraEnabled() const override { *g_player_trace += 'F'; return free_camera; }
    bool getOverheadCameraEnabled() const override { *g_player_trace += 'O'; return overhead_cam; }
    unsigned int getHealRepairedAtTick() const override { *g_player_trace += 'E'; return heal_tick; }
    unsigned int getGaveAmmoAtTick() const override { *g_player_trace += 'a'; return ammo_tick; }
    bool getIsGivingAbility() const override { *g_player_trace += 'b'; return giving_ability; }
    bool getIsRepairing() const override { *g_player_trace += 'r'; return repairing; }
    bool getIsGivingReplenish() const override { *g_player_trace += 'p'; return giving_replenish; }
};
struct KitAdapter : HudInformationAdapter {
    bool spawn_show = false;
    int writes = 0;
    bool setBool(std::string, bool) override { g_kit_trace += 'B'; ++writes; return true; }
    bool getBool(std::string) override { g_kit_trace += 'b'; return spawn_show; }
};
struct InitLayer : HudInformationLayer {
    std::vector<std::string> binds;
    int registerBool(const std::string& n, bool*) override { binds.push_back("B:" + n); return 1; }
    int registerInt(const std::string& n, int*) override { binds.push_back("I:" + n); return 1; }
    int registerFloat(const std::string& n, float*) override { binds.push_back("F:" + n); return 1; }
    int registerString(const std::string& n, const char**) override { binds.push_back("S:" + n); return 1; }
    int registerWideString(const std::string& n, const wchar_t**) override { binds.push_back("W:" + n); return 1; }
};
struct KitInformation : HudInformationLayer {
    int updated_team = -1;
    std::string death;
    void updateKits(int team) override { g_kit_trace += 'I'; updated_team = team; }
    void setDeathMessage(std::wstring) override { g_kit_trace += 'D'; death = "suicide"; }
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
    std::wstring getLocalizedString(std::string key) override { g_kit_trace += 'N'; localized_key = key; return L"suicide"; }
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
        logic.request_kind = 0; logic.request_kit = 0; logic.request_unlock = 0; logic.request_team = 0;
        adapter.spawn_show = false; adapter.writes = 0;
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
            player.unlocked = unlocked != 0; hud.mode = mode; adapter.spawn_show = spawnshow != 0;
        } else if (op == "reset") sel->reset();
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
    int post_category = -1, post_id = -1;
    bool post_null = false;
    std::vector<int> regs;
    unsigned int postEvent(EventCategory, EventNode*, float) override { return 0; }
    unsigned int postEvent(EventCategory c, unsigned int i, void* d, float) override {
        g_vehicle_trace += 'E'; post_category = int(c); post_id = int(i); post_null = d == nullptr; return 0;
    }
    unsigned int postEventNextUpdate(EventCategory, EventNode*) override { return 0; }
    unsigned int postEventNextUpdate(EventCategory, unsigned int, void*) override { return 0; }
    bool processEvents(float) override { return true; }
    void removePendingEvents() override {}
    bool removeEvent(unsigned int) override { return true; }
    bool registerEventHandler(EventCategory c, IEventListener*, int) override { regs.push_back((int)c); return true; }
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
            " f148=%s f164=%s f18c=%d f1a0=%s f1a4=%s | ptr=%d loaded=%s pos=%d emode=%d trace=%s\n",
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
            hud.ptr ? 1 : 0, loaded.c_str(), g_ammo_positioned ? 1 : 0, hud.enable_mode,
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

namespace {
static int64_t vnothing() { return 0; }
template <class M> static size_t vslot(M method)
{
    ptrdiff_t raw[2];
    static_assert(sizeof method == sizeof raw, "virtual method pointer is two words");
    std::memcpy(raw, &method, sizeof raw);
    return (raw[0] - 1) / 8;
}
struct VTable {
    void* slots[400];
    VTable() { for (int i = 0; i < 400; ++i) slots[i] = reinterpret_cast<void*>(&vnothing); }
    template <class M, class F> VTable& on(M method, F* function)
    {
        slots[vslot(method)] = reinterpret_cast<void*>(function);
        return *this;
    }
};
struct TemplateStub;
struct FakeObj {
    alignas(16) unsigned char raw[sizeof(world::IObject)];
    Mat4 transform;
    Vec3 position;
    Vec3 velocity;
    const std::string* name_ptr;
    TemplateStub* tpl;
    void* qi[8];
    unsigned qi_iid[8];
    int qi_count;
};
static FakeObj* fo(world::IObject* self) { return reinterpret_cast<FakeObj*>(self); }
static VTable& object_table()
{
    static VTable t;
    t.on(&world::IObject::queryInterface, +[](world::IObject* self, unsigned iid) -> void* {
        FakeObj* o = fo(self);
        for (int i = 0; i < o->qi_count; ++i) if (o->qi_iid[i] == iid) return o->qi[i];
        return nullptr;
    });
    t.on(&world::IObject::getAbsoluteTransformation, +[](world::IObject* self) -> const Mat4* {
        return &fo(self)->transform;
    });
    t.on(&world::IObject::getChild, +[](world::IObject* self) -> world::IObject* {
        return static_cast<world::IObject*>(object_child_value(self));
    });
    t.on(&world::IObject::getName, +[](world::IObject* self) -> const std::string* {
        return fo(self)->name_ptr;
    });
    return t;
}
static void fake_init(FakeObj* o)
{
    std::memset(static_cast<void*>(o), 0, sizeof(*o));
    world::IObject* obj = reinterpret_cast<world::IObject*>(o->raw);
    object_zero(obj);
    object_vtable(obj, object_table().slots);
    o->qi_count = 0;
    o->transform = Mat4{};
}
static void fake_template(FakeObj* o, TemplateStub* t) {
    o->tpl = t;
    object_template(reinterpret_cast<world::IObject*>(o->raw), reinterpret_cast<const world::IObjectTemplate*>(t));
}
static world::IObject* fake_obj(FakeObj* o) { return reinterpret_cast<world::IObject*>(o->raw); }
static void fake_qi(FakeObj* o, unsigned iid, void* ptr)
{
    if (o->qi_count < 8) { o->qi_iid[o->qi_count] = iid; o->qi[o->qi_count] = ptr; ++o->qi_count; }
}
struct BundleTplStub {
    void** table;
    unsigned cid;
    unsigned pad0;
    unsigned char pad[680 - 16];
    Vec3 maxrot;
};
static_assert(offsetof(BundleTplStub, maxrot) == 680, "bundle template offset");
struct BundleObj { FakeObj obj; BundleTplStub tpl; Vec3 rot; };
static VTable& bundle_table()
{
    static VTable t;
    t.on(&world::RotationalBundle::getCurrentRotation, +[](BundleObj* b) -> const Vec3* { return &b->rot; });
    t.on(&world::IObject::getChild, +[](BundleObj* b) -> world::IObject* {
        return static_cast<world::IObject*>(object_child_value(fake_obj(&b->obj)));
    });
    return t;
}
struct HeightmapStub { void** table; float sea; };
static VTable& heightmap_table()
{
    static VTable t;
    t.on(&world::IHeightmapCluster::getSeaWaterLevel, +[](HeightmapStub* s) -> float { g_vehicle_trace += 'W'; return s->sea; });
    return t;
}
struct PhysicsStub { void** table; Vec3 vel; };
static VTable& physics_table()
{
    static VTable t;
    t.on(&world::IPhysicsNode::getPositionalSpeed, +[](PhysicsStub* s) -> const Vec3& { g_vehicle_trace += 'p'; return s->vel; });
    return t;
}

struct TemplateStub { void** table; unsigned cid; std::string name; };
static VTable& template_table()
{
    static VTable t;
    t.on(&world::IObjectTemplate::getClassID, +[](TemplateStub* s) -> unsigned { g_vehicle_trace += 'D'; return s->cid; });
    t.on(&world::IObjectTemplate::queryInterface, +[](TemplateStub* s, unsigned) -> void* { g_vehicle_trace += 'Q'; return nullptr; });
    t.on(&world::IObjectTemplate::getName, +[](TemplateStub* s) -> const std::string* { return &s->name; });
    return t;
}
static TemplateStub* make_template(unsigned cid, const char* name = "template")
{
    TemplateStub* t = new TemplateStub{template_table().slots, cid, name};
    return t;
}

struct CameraStub { void** table; Mat4 m; int view_mode; bool toggle_mouse_look; };
static VTable& camera_table()
{
    static VTable t;
    t.on(&world::ICameraObject::getTransformation, +[](CameraStub* c, float) -> const Mat4* {
        g_vehicle_trace += 't'; return &c->m;
    });
    t.on(&world::ICameraObject::getViewMode, +[](CameraStub* c) -> int { return c->view_mode; });
    t.on(&world::ICameraObject::getToggleMouseLook, +[](CameraStub* c) -> bool { return c->toggle_mouse_look; });
    return t;
}

struct ArmorStub { void** table; float hp; float max; };
static VTable& armor_table()
{
    static VTable t;
    t.on(&world::IArmorGLComp::getHitPoints, +[](ArmorStub* a) -> float { g_vehicle_trace += 'h'; return a->hp; });
    t.on(&world::IArmorGLComp::getMaxHitPoints, +[](ArmorStub* a) -> float { g_vehicle_trace += 'm'; return a->max; });
    return t;
}

struct VehicleHudStub {
    void** table;
    std::string icon;
    world::VehicleHudInfo info;
    world::VehicleHudIcons* icons;
    int gui_true;
    int gui_false;
    bool injury;
    bool panting;
    void* post;
};
static VTable& vehicle_hud_table()
{
    static VTable t;
    t.on(&world::IVehicleHudComp::getHudInfo, +[](VehicleHudStub* s) -> world::VehicleHudInfo* { g_vehicle_trace += 'd'; return &s->info; });
    t.on(&world::IVehicleHudComp::getVehicleIcon, +[](std::string* out, VehicleHudStub* s, int) { g_vehicle_trace += 'v'; new (out) std::string(s->icon); });
    t.on(&world::IVehicleHudComp::getGuiIndex, +[](VehicleHudStub* s, bool b) -> int { g_vehicle_trace += 'g'; return b ? s->gui_true : s->gui_false; });
    t.on(&world::IVehicleHudComp::playInjurySound, +[](VehicleHudStub* s) { g_vehicle_trace += 'n'; s->injury = true; });
    t.on(&world::IVehicleHudComp::playingPantingSound, +[](VehicleHudStub* s, bool v) { g_vehicle_trace += 'o'; s->panting = v; });
    t.on(&world::IVehicleHudComp::getEnablePostProcessing, +[](VehicleHudStub* s, int) -> world::IPostProcessComp* { g_vehicle_trace += 'e'; return static_cast<world::IPostProcessComp*>(s->post); });
    t.on(&world::IVehicleHudComp::getHudIcons, +[](VehicleHudStub* s) -> world::VehicleHudIcons* { return s->icons; });
    return t;
}

struct WeaponHudStub {
    void** table;
    int gui_true;
    int gui_false;
    int lock_state;
    world::WeaponHudInfo info;
};
static VTable& weapon_hud_table()
{
    static VTable t;
    t.on(&world::IWeaponHudComp::getGuiIndex, +[](WeaponHudStub* s, bool b) -> int { g_vehicle_trace += 'G'; return b ? s->gui_true : s->gui_false; });
    t.on(&world::IWeaponHudComp::getHudInfo, +[](WeaponHudStub* s) -> world::WeaponHudInfo* { g_vehicle_trace += 'd'; return &s->info; });
    t.on(&world::IWeaponHudComp::setLockState, +[](WeaponHudStub* s, world::WarningState st) { g_vehicle_trace += 'L'; s->lock_state = (int)st; });
    return t;
}
struct PostStub {
    void** table;
    world::PostProcessInfo info;
};
static VTable& post_table()
{
    static VTable t;
    t.on(&world::IPostProcessComp::getInfo, +[](PostStub* s) -> world::PostProcessInfo* { g_vehicle_trace += 'i'; return &s->info; });
    return t;
}
struct SquadStub { void** table; void* cam; };
static VTable& squad_table()
{
    static VTable t;
    t.on(&dice::hfe::ISquadManager::getCommanderCam, +[](SquadStub* s, int) -> void* { g_vehicle_trace += 'C'; return s->cam; });
    return t;
}
struct ClassStub { void** table; void* singleton; };
static VTable& class_table()
{
    static VTable t;
    t.on(&dice::hfe::IClassManager::getSingleton, +[](ClassStub* s, const std::string&) -> dice::hfe::IBase* { g_vehicle_trace += 's'; return static_cast<dice::hfe::IBase*>(s->singleton); });
    return t;
}
struct GameStub { void** table; bool demo; };
static VTable& game_table()
{
    static VTable t;
    t.on(&dice::hfe::IGame::isPlayingDemo, +[](GameStub* s) -> bool { g_vehicle_trace += 'z'; return s->demo; });
    return t;
}
struct FrameworkStub { void** table; float freq; float roll; float scale; float interference; };
static void framework_freq(FrameworkStub* s, float v) { g_vehicle_trace += 'F'; s->freq = v; }
static void framework_roll(FrameworkStub* s, float v) { g_vehicle_trace += 'R'; s->roll = v; }
static void framework_scale(FrameworkStub* s, float v) { g_vehicle_trace += 'S'; s->scale = v; }
static void framework_interference(FrameworkStub* s, float v) { g_vehicle_trace += 'I'; s->interference = v; }
static VTable& framework_table()
{
    static VTable t;
    t.slots[0x04 / 4] = reinterpret_cast<void*>(&framework_interference);
    t.slots[0x0C / 4] = reinterpret_cast<void*>(&framework_roll);
    t.slots[0x14 / 4] = reinterpret_cast<void*>(&framework_freq);
    t.slots[0x1C / 4] = reinterpret_cast<void*>(&framework_scale);
    return t;
}

struct SoldierFaceStub { void** table; bool can_fire; };
static VTable& soldier_face_table()
{
    static VTable t;
    t.on(&world::ISoldier::getCanFireWeapon, +[](SoldierFaceStub* s) -> bool { g_vehicle_trace += 'f'; return s->can_fire; });
    return t;
}
struct PcoStub {
    void** table;
    bool occupied;
    world::IPlayer* occupant;
    std::map<int, world::IPlayerControlObject*> pcos;
    world::IObject* weapons[4];
    bool sprinting;
    float stamina;
    bool ducking;
    void* soldier_face;
    world::IObject* iobject;
};
static VTable& pco_table()
{
    static VTable t;
    t.on(&world::IPlayerControlObject::queryInterface, +[](PcoStub* s, unsigned iid) -> void* {
        if (iid == world::IID_ISoldier) return s->soldier_face;
        if (iid == world::IID_IObject) return s->iobject;
        return nullptr;
    });
    t.on(&world::IPlayerControlObject::isOccupied, +[](PcoStub* s) -> bool { g_vehicle_trace += 'o'; return s->occupied; });
    t.on(&world::IPlayerControlObject::getOccupingPlayer, +[](PcoStub* s) -> world::IPlayer* { g_vehicle_trace += 'q'; return s->occupant; });
    t.on(&world::IPlayerControlObject::getPcos, +[](PcoStub* s) -> std::map<int, world::IPlayerControlObject*>* { g_vehicle_trace += 'x'; return &s->pcos; });
    t.on(&world::IPlayerControlObject::getActiveWeapon, +[](PcoStub* s, int i) -> world::IObject* { g_vehicle_trace += 'w'; return (i >= 0 && i < 4) ? s->weapons[i] : nullptr; });
    t.on(&world::IPlayerControlObject::getIsSprinting, +[](PcoStub* s) -> bool { g_vehicle_trace += 'b'; return s->sprinting; });
    t.on(&world::IPlayerControlObject::getSprintStamina, +[](PcoStub* s) -> float { g_vehicle_trace += 'n'; return s->stamina; });
    t.on(&world::IPlayerControlObject::getIsDucking, +[](PcoStub* s) -> bool { g_vehicle_trace += 'u'; return s->ducking; });
    return t;
}

struct SeatEntry {
    PcoStub pco{};
    FakeObj obj{};
    TemplateStub tpl{};
    FakeObj ridden{};
    TemplateStub ridden_tpl{};
    VehicleHudStub vhud{};
    KitPlayer occupant;
    std::vector<BundleObj*> bundles;
};

struct WarningStub {
    void** table;
    int state;
    world::WarningHudInfo info;
    std::string icons;
};
static VTable& warning_table()
{
    static VTable t;
    t.on(&world::IWarningHudComp::setWarningState, +[](WarningStub* s, world::WarningState st) { g_vehicle_trace += 'w'; s->state = (int)st; });
    t.on(&world::IWarningHudComp::getWarningState, +[](WarningStub* s) -> world::WarningState { g_vehicle_trace += 'e'; return (world::WarningState)s->state; });
    t.on(&world::IWarningHudComp::getHudInfo, +[](WarningStub* s) -> world::WarningHudInfo* { g_vehicle_trace += 'i'; return &s->info; });
    t.on(&world::IWarningHudComp::getHudIcons, +[](WarningStub* s) -> std::string* { g_vehicle_trace += 'k'; return &s->icons; });
    return t;
}
struct VehicleRig {
    bool vinfo_present = false;
    bool is_default_vehicle = false;
    bool root_pco_present = false;
    std::string root_hud_name;
    int root_max_climb_speed = 10;
    TemplateStub vtpl{};
    bool arg_has_turret = false;
    float unknown28c = 0.0f;
    bool template_present = true;
    bool is_local_player = false;
    bool display_selection_on_enter = false;
    bool messages_present = false;
    alignas(16) unsigned char messages_buf[sizeof(HudMessages)];
    HudMessages* msg = nullptr;
    std::vector<SeatEntry*> seats;
    bool soldier_present = false;
    bool armor_present_flag = false;
    bool kit_hud_present = false;
    bool pco_present = false;
    bool face_present = false;
    bool hud_commander_shown = false;
    PcoStub pco{};
    SoldierFaceStub face{};
    FakeObj soldier{};
    bool adapter_present = true;
    float adapter_alpha = 1.0f;
    std::string adapter_key;
    bool player_camera_present = false;
    CameraStub camera{nullptr, Mat4{}, 0, false};
    bool v_armor_present = false;
    ArmorStub armor{nullptr, 0.0f, 1.0f};
    bool vehicle_hud_present = false;
    VehicleHudStub vhud{nullptr, "", world::VehicleHudInfo{}, nullptr, 0, 0, false, false, nullptr};
    FakeObj vehicle{};
    FakeObj root{};
    FakeObj weapon{};
    WeaponHudStub whud{nullptr, 0, 0, 0};
    int vehicle_cid = 12345;
    bool has_vehicle = false;
    bool parent_present = false;
    bool parent_pco_present = false;
    bool weapon_present = false;
    unsigned weapon_flags = 0;
    bool weapon_hud_present = false;
    float adapter_float_value = 1.0f;
    bool map_present = false;
    bool overhead_zoom_active = false;
    bool framework_present = false;
    bool post_present = false;
    bool cam_present = false;
    bool cam_hud_present = false;
    bool game_present = false;
    bool game_demo = false;
    bool use_selection_icons = false;
    bool weapon_display_select = false;
    alignas(16) unsigned char map_buf[sizeof(HudMap)];
    FrameworkStub framework{nullptr, 0.0f, 0.0f, 0.0f, 0.0f};
    PostStub post{nullptr, world::PostProcessInfo{0.0f, 0.0f, 0.0f, 0.0f}};
    SquadStub squad{nullptr, nullptr};
    ClassStub classes{nullptr, nullptr};
    GameStub gamestub{nullptr, false};
    FakeObj cam_obj{};
    HeightmapStub heightmap{nullptr, 0.0f};
    PhysicsStub physics{nullptr, Vec3{0.0f, 0.0f, 0.0f}};
    bool physics_present = false;
    unsigned weapon_m8 = 0;
    unsigned weapon_m10 = 0;
    WarningStub warning{nullptr, 0, world::WarningHudInfo{}, ""};
    bool warning_present = false;
    alignas(16) unsigned char firearm_buf[sizeof(world::GenericFireArmTemplate)];
    TemplateStub parent_tpl{};
    alignas(16) unsigned char cross_parent_buf[0x400];
    world::IPlayer* cross_occupant = nullptr;
    int weapon_cid = 38099;
    int parent_cid = 38035;
    bool parent_obj_present = true;
    int cross_occupant_mode = 0;
    int cross_can = 0;
    int cross_cannot = 0;
    unsigned cross_timer = 0;
    unsigned cross_cross = 0;
    bool msg_present = false;
    unsigned msg_f00 = 0;
    unsigned msg_f04 = 0;
    unsigned msg_f08 = 0;
    unsigned msg_f0c = 0;
    int player_from_mode = 0;
    int event_player_mode = 0;
    int local_id = 1;
    int other_id = 1;
    KitPlayer other_player;
};
static VehicleRig* g_vrig = nullptr;
static VTable& cross_parent_table()
{
    static VTable t;
    t.on(&world::IPlayerControlObject::getOccupingPlayer, +[](FakeObj*) -> world::IPlayer* { g_vehicle_trace += 'q'; return g_vrig ? g_vrig->cross_occupant : nullptr; });
    return t;
}
static VTable& map_table()
{
    static VTable t;
    t.on(&dice::meme::Bf2MenuMapNode::updateViewBounds, +[](dice::meme::Bf2MenuMapNode*) { g_vehicle_trace += 'U'; });
    t.on(&dice::meme::Bf2MenuMapNode::recenterOnPlayer, +[](dice::meme::Bf2MenuMapNode*) { g_vehicle_trace += 'R'; });
    return t;
}
} // namespace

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
    std::string float_key; float float_value = 1.0f;
    bool setBool(std::string key, bool value) override {
        g_vehicle_trace += 'B'; mine_key = key; mine_value = value; mine_set = true; return true;
    }
    float getFloat(std::string key) override {
        g_vehicle_trace += 'f'; float_key = key; return float_value;
    }
    bool setFloat(std::string key, float value) override {
        g_vehicle_trace += 'F'; float_key = key; float_value = value; return true;
    }
};
struct VehicleHud : BF2HudManager {
    VehicleAdapter* adapter = nullptr;
    world::Kit* kit = nullptr;
    HudMessages* messages = nullptr;
    int mode_set = -1;
    bool mode_set_prev = false;
    std::string localized_key;
    int help_id = -1;
    bool commander_shown = false;
    int hud_mode = 0;
    bool hud_commander_mode = false;
    bool hud_player_alive = false;
    int vehicle_type = -1;
    bool paint = false;
    HudVehicleInformation* self = nullptr;
    HudVehicleInformation* getVehicleInformation() override { return self; }
    dice::hfe::menu::Ref2System* getSystem() override { return nullptr; }
    HudMessages* getMessages() override { g_vehicle_trace += 'M'; return messages; }
    void setMode(int mode, bool prev) override { g_vehicle_trace += 'Z'; mode_set = mode; mode_set_prev = prev; }
    world::Kit* getPlayerKit(world::IPlayer*) override { g_vehicle_trace += 'K'; return kit; }
    HudInformationAdapter* getInformationAdapter() override { return adapter; }
    HudMap* map = nullptr;
    HudMap* getMap() override { g_vehicle_trace += 'y'; return map; }
    std::wstring getLocalizedString(std::string key) override {
        g_vehicle_trace += 'N';
        localized_key = key;
        if (key == "HUD_HUD_SQUADINFO_COMMANDER") return L"commander";
        if (key == "HUD_HUD_SQUADINFO_SQUADLEADER") return L"leader";
        if (key == "HUD_HUD_SQUADINFO_SQUADMEMBER") return L"member";
        return L"other";
    }
    void disableVOHelpMessage(int id) override { g_vehicle_trace += 'V'; help_id = id; }
    bool isCommanderShown() override { g_vehicle_trace += 'Q'; return commander_shown; }
    int getMode() override { g_vehicle_trace += 'g'; return hud_mode; }
    bool isCommanderMode(int) override { g_vehicle_trace += 'm'; return hud_commander_mode; }
    bool isPlayerAlive(world::IPlayer*) override { g_vehicle_trace += 'a'; return hud_player_alive; }
    int getPlayerVehicleType(world::IPlayer*) override { g_vehicle_trace += 'T'; return vehicle_type; }
    void disablePointer() override { g_vehicle_trace += 'X'; }
    bool getPaint() override { g_vehicle_trace += 'Y'; return paint; }
};
struct VehiclePlayers : world::PlayerManager {
    world::IPlayer* result = nullptr;
    world::IPlayer* from_id = nullptr;
    world::IPlayer* getLocalHumanPlayer() override { g_vehicle_trace += 'P'; return result; }
    world::IPlayer* getPlayerFromId(int) override { g_vehicle_trace += 'I'; return from_id; }
};
struct VehicleLogic : LogicBoundary {
    int status = 4;
    void suicide() override {}
    bool selectKitAndUnlockLevel(world::IPlayer*, int, int) override { return false; }
    bool selectTeam(world::IPlayer*, int) override { return false; }
    int getGameStatus() override { return status; }
};

static void collect_registry(dice::meme::NameTreeNode* n, const std::string& prefix, std::vector<std::string>& out) {
    for (; n; n = n->next) {
        if (n->isContainer()) {
            const char* nm = n->getName();
            std::string p = prefix + (prefix.empty() ? "" : "/") + (nm ? nm : "");
            collect_registry(n->getChildren(), p, out);
        } else if (n->getObject()) {
            const char* nm = n->getName();
            out.push_back(prefix + "/" + (nm ? nm : ""));
        }
    }
}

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
    VehicleRig rig;
    RecordingSystem sys;
    InitLayer layer;
    world::playerManager = &players;
    gameLogic = &logic;
    hudManager = &hud;
    eventManager = &events;
    hud.adapter = &adapter;
    g_player_trace = &g_vehicle_trace;
    std::vector<unsigned char> kitStorage(sizeof(world::Kit), 0);
    world::Kit* kit = reinterpret_cast<world::Kit*>(kitStorage.data());
    setKitAbility(kit, nullptr);
    setKitVehicleHud(kit, nullptr);
    hud.kit = kit;
    auto makeV = []() {
        HudVehicleInformation* p = new HudVehicleInformation;
        for (float& x : p->m_playerSprintColor) x = 0.0f;
        for (float& x : p->m_vehicleSprintColor) x = 0.0f;
        for (float& x : p->m_nightVisionColor) x = 0.0f;
        p->m_bottomLeftHealthFadedAlpha = 0.0f;
        p->m_bottomLeftVehicleFadedAlpha = 0.0f;
        p->m_unknown28c = 0.0f;
        p->m_field01c = 0.0f;
        p->m_occupiedData = new dice::meme::BfOccupiedVehicleData("OccupiedData");
        for (int i = 0; i < 10; ++i) { p->m_occupantX[i] = 0; p->m_occupantY[i] = 0; }
        return p;
    };
    auto dropV = [](HudVehicleInformation* p) {
        if (!p) return;
        // The class frees operator-new strings with delete[] in its destructor; the check
        // rebuilds with libstdc++, so skip the destructor and reclaim the storage only.
        ::operator delete(p);
    };
    HudVehicleInformation* v = makeV();
    hud.self = v;
    unsigned init_occupied = 0, init_blinks = 0;
    std::vector<std::string> init_sys;
    std::vector<std::string> init_binds;
    rig.camera.table = camera_table().slots;
    rig.armor.table = armor_table().slots;
    rig.vhud.table = vehicle_hud_table().slots;
    rig.whud.table = weapon_hud_table().slots;
    rig.post.table = post_table().slots;
    rig.squad.table = squad_table().slots;
    rig.classes.table = class_table().slots;
    rig.gamestub.table = game_table().slots;
    rig.framework.table = framework_table().slots;
    rig.heightmap.table = heightmap_table().slots;
    rig.physics.table = physics_table().slots;
    rig.warning.table = warning_table().slots;
    rig.pco.table = pco_table().slots;
    g_vrig = &rig;
    rig.face.table = soldier_face_table().slots;
    rig.face.can_fire = false;
    fake_init(&rig.vehicle);
    fake_init(&rig.root);
    fake_init(&rig.soldier);
    fake_init(&rig.weapon);
    fake_init(&rig.cam_obj);
    auto resetRig = [&]() {
        rig.adapter_present = true; rig.adapter_alpha = 1.0f; rig.adapter_key.clear();
        adapter.float_key.clear(); adapter.float_value = 1.0f;
        rig.player_camera_present = false;
        std::memset(rig.camera.m.m, 0, sizeof(rig.camera.m.m));
        rig.camera.view_mode = 0; rig.camera.toggle_mouse_look = false;
        rig.v_armor_present = false; rig.armor.hp = 0.0f; rig.armor.max = 1.0f;
        rig.vehicle_hud_present = false;
        rig.vhud.icon.clear(); rig.vhud.info = world::VehicleHudInfo{};
        rig.vhud.icons = nullptr; rig.vhud.gui_true = 0; rig.vhud.gui_false = 0;
        rig.vhud.injury = false; rig.vhud.panting = false; rig.vhud.post = nullptr;
        rig.whud.gui_true = 0; rig.whud.gui_false = 0; rig.whud.lock_state = 0;
        rig.vehicle_cid = 12345; rig.has_vehicle = false;
        rig.parent_present = false; rig.parent_pco_present = false;
        rig.weapon_present = false; rig.weapon_flags = 0; rig.weapon_hud_present = false;
        rig.adapter_float_value = 1.0f; adapter.float_key.clear(); adapter.float_value = 1.0f;
        rig.map_present = false; rig.overhead_zoom_active = false;
        std::memset(rig.map_buf, 0, sizeof rig.map_buf);
        {
            HudMap* m = reinterpret_cast<HudMap*>(rig.map_buf);
            static const int initial_saved[10] = {1, 1, 0, 1, 0, 1, 1, 1, 1, 1};
            for (int i = 0; i != 10; ++i) m->m_field69c[i] = initial_saved[i];
            m->m_zoomLevel = 1;
        }
        hud.paint = false; hud.vehicle_type = -1;
        rig.event_player_mode = 0; rig.local_id = 1; rig.other_id = 1;
        rig.other_player = KitPlayer();
        rig.framework_present = false; rig.post_present = false;
        rig.cam_present = false; rig.cam_hud_present = false;
        rig.game_present = false; rig.game_demo = false;
        rig.use_selection_icons = false; rig.weapon_display_select = false;
        rig.framework.freq = 0.0f; rig.framework.roll = 0.0f; rig.framework.scale = 0.0f; rig.framework.interference = 0.0f;
        rig.post.info = world::PostProcessInfo{0.0f, 0.0f, 0.0f, 0.0f};
        rig.vhud.info.useSelectionIcons = false;
        rig.whud.info = world::WeaponHudInfo{};
        rig.squad.cam = nullptr; rig.classes.singleton = nullptr; rig.gamestub.demo = false;
        hud.map = nullptr;
        rig.heightmap.sea = 0.0f;
        rig.physics_present = false; rig.physics.vel = Vec3{0.0f, 0.0f, 0.0f};
        rig.weapon_m8 = 0; rig.weapon_m10 = 0;
        rig.warning.state = 0; rig.warning.info = world::WarningHudInfo{}; rig.warning.icons.clear();
        rig.warning_present = false;
        rig.cross_occupant = nullptr; rig.weapon_cid = 38099; rig.parent_cid = 38035;
        rig.parent_obj_present = true; rig.cross_occupant_mode = 0;
        rig.cross_can = 0; rig.cross_cannot = 0; rig.cross_timer = 0; rig.cross_cross = 0;
        rig.msg_present = false; rig.msg_f00 = 0; rig.msg_f04 = 0; rig.msg_f08 = 0; rig.msg_f0c = 0;
        rig.player_from_mode = 0;
        rig.soldier_present = false; rig.armor_present_flag = false;
        rig.kit_hud_present = false; rig.pco_present = false; rig.face_present = false;
        rig.hud_commander_shown = false;
        for (SeatEntry* se : rig.seats) { for (BundleObj* b : se->bundles) delete b; delete se; }
        rig.seats.clear();
        rig.vinfo_present = false; rig.is_default_vehicle = false; rig.root_pco_present = false;
        rig.root_hud_name.clear(); rig.root_max_climb_speed = 10; rig.arg_has_turret = false;
        rig.unknown28c = 0.0f; rig.template_present = true; rig.is_local_player = false;
        rig.display_selection_on_enter = false; rig.messages_present = false;
        std::memset(rig.messages_buf, 0, sizeof(rig.messages_buf));
        rig.msg = reinterpret_cast<HudMessages*>(rig.messages_buf);
        hud.messages = nullptr; hud.mode_set = -1; hud.mode_set_prev = false; rig.pco.pcos.clear();
        rig.pco.occupied = false; rig.pco.occupant = nullptr; rig.pco.pcos.clear();
        for (world::IObject*& w : rig.pco.weapons) w = nullptr;
        rig.pco.sprinting = false; rig.pco.stamina = 0.0f; rig.pco.ducking = false;
        rig.pco.soldier_face = nullptr; rig.pco.iobject = nullptr;
        rig.face.can_fire = false;
        fake_init(&rig.vehicle); fake_init(&rig.root); fake_init(&rig.soldier); fake_init(&rig.weapon);
    };
    auto configureVehicle = [&]() {
        fake_init(&rig.vehicle); fake_init(&rig.root); fake_init(&rig.weapon);
        world::IObject* obj = fake_obj(&rig.vehicle);
        rig.vtpl.table = template_table().slots; rig.vtpl.cid = rig.vehicle_cid; rig.vtpl.name = "veh";
        fake_template(&rig.vehicle, rig.template_present ? &rig.vtpl : nullptr);
        object_vehicle_hud(obj, rig.vehicle_hud_present ? &rig.vhud : nullptr);
        object_warning_hud(obj, rig.warning_present ? &rig.warning : nullptr);
        fake_qi(&rig.vehicle, world::IID_IPlayerControlObject, rig.root_pco_present ? &rig.pco : nullptr);
        object_parent(obj, rig.parent_present ? fake_obj(&rig.root) : nullptr);
        fake_qi(&rig.root, world::IID_IPlayerControlObject, rig.parent_pco_present ? &rig.pco : nullptr);
        world::IObject* wobj = fake_obj(&rig.weapon);
        object_flags(wobj, rig.weapon_flags);
        object_weapon_hud(wobj, rig.weapon_hud_present ? &rig.whud : nullptr);
        rig.pco.table = pco_table().slots;
        rig.pco.weapons[0] = rig.weapon_present ? wobj : nullptr;
        player.vehicle = rig.has_vehicle ? obj : nullptr;
        player.default_vehicle = rig.is_default_vehicle ? obj : nullptr;
        hud.adapter = &adapter;
        rig.vhud.info.useSelectionIcons = rig.use_selection_icons;
        rig.whud.info.displaySelectOnActivation = rig.weapon_display_select;
        rig.vhud.post = rig.post_present ? &rig.post : nullptr;
        *reinterpret_cast<void***>(rig.map_buf) = map_table().slots;
        rig.map_present ? reinterpret_cast<HudMap*>(rig.map_buf)->m_overheadZoomActive = rig.overhead_zoom_active : false;
        hud.map = rig.map_present ? reinterpret_cast<HudMap*>(rig.map_buf) : nullptr;
        rig.vhud.info.hudName = rig.root_hud_name;
        rig.vhud.info.maxClimbSpeed = rig.root_max_climb_speed;
        rig.vhud.info.hasTurretIcon = rig.arg_has_turret;
        player.camera = rig.player_camera_present ? reinterpret_cast<world::ICameraObject*>(&rig.camera) : nullptr;
        setKitVehicleHud(kit, rig.kit_hud_present ? reinterpret_cast<world::IObjectComponent*>(&rig.vhud) : nullptr);
        world::IObject* camobj = fake_obj(&rig.cam_obj);
        object_vehicle_hud(camobj, rig.cam_hud_present ? &rig.vhud : nullptr);
        rig.squad.cam = rig.cam_present ? camobj : nullptr;
        rig.classes.singleton = rig.framework_present ? &rig.framework : nullptr;
        rig.gamestub.demo = rig.game_demo;
        dice::hfe::classManager = reinterpret_cast<dice::hfe::ClassManager*>(&rig.classes);
        dice::hfe::squadManager = reinterpret_cast<dice::hfe::IBase*>(&rig.squad);
        dice::hfe::game = rig.game_present ? reinterpret_cast<dice::hfe::IGame*>(&rig.gamestub) : nullptr;
    };
    auto resetWorld = [&]() {
        players.result = nullptr; players.from_id = nullptr; logic.status = 4; hud.kit = nullptr;
        setKitAbility(kit, nullptr);
        setKitVehicleHud(kit, nullptr);
        ability.heal_active = ability.repair_active = ability.ammo_active = false;
        ability.heal_sound = ability.repair_sound = ability.ammo_sound = false;
        adapter.mine_value = false; adapter.mine_set = false; adapter.mine_key.clear();
        events.post_category = -1; events.post_id = -1; events.post_null = false;
        player.alive = false; player.leader = false; player.unlocked = false;
        player.kit = 2; player.chosen = 0; player.squad = 0; player.team = 1;
        player.commander = false; player.mandown = false; player.gasmask = false;
        player.free_camera = false; player.overhead_cam = false; player.id = 1;
        dice::hfe::WorldPref::mTickCount = 0;
        player.nv_power = 1.0f; player.crosshair_fade = 0.0f; player.heal_tick = 0; player.ammo_tick = 0;
        player.giving_ability = false; player.repairing = false; player.giving_replenish = false;
        player.vehicle = nullptr; player.default_vehicle = nullptr; player.camera = nullptr;
        player.name = "player";
        hud.adapter = &adapter;
        hud.localized_key.clear(); hud.help_id = -1; hud.commander_shown = false;
        hud.hud_mode = 0; hud.hud_commander_mode = false; hud.hud_player_alive = false;
        hud.mode_set = -1; hud.mode_set_prev = false;
        resetRig();
        g_vehicle_trace.clear();
        init_occupied = 0; init_blinks = 0; init_sys.clear(); init_binds.clear();
    };
    auto txt = [](const std::string& value) { return value.empty() ? std::string("-") : value; };
    unsigned last_bits = 0;
    auto print = [&]() {
        std::string warns;
        for (int w : v->m_warningSources) warns += (warns.empty() ? "" : ",") + std::to_string(w);
        if (warns.empty()) warns = "-";
        auto join_icons = [&]() { std::string s; for (int i = 0; i < 10; ++i) { int vv = 0; if (v->m_occupiedData) { auto it = v->m_occupiedData->m_occupantIcons.find(i); if (it != v->m_occupiedData->m_occupantIcons.end()) vv = it->second; } s += (s.empty() ? "" : ",") + std::to_string(vv); } return s; };
        auto join_ixy = [&](const int* arr) { std::string s; for (int i = 0; i < 10; ++i) s += (s.empty() ? "" : ",") + std::to_string(arr[i]); return s; };
        auto join_shows = [&]() { std::string s; for (int i = 0; i < 10; ++i) s += v->m_occupantShow[i] ? "1" : "0"; return s; };
        auto join_names = [&]() { std::string s; for (int i = 0; i < 10; ++i) s += (s.empty() ? "" : ",") + ctxt(v->m_occupantNames[i]); return s; };
        auto join_col = [&](int k) { std::string s; for (int i = 0; i < 10; ++i) s += (s.empty() ? "" : ",") + sb(v->m_occupantColors[i][k]); return s; };
        std::string evstr = std::string(v->m_warningIconShow ? "1" : "0") + ":" + txt(v->m_warningIconPath) + ":" + std::to_string(v->m_field0a8) + ":" + std::to_string(v->m_field0ac) + ":" + std::to_string(v->m_field0b0) + ":" + sb(v->m_field0b4) + ":" + sb(v->m_field2a4) + ":" + sb(v->m_field2a8);
        std::string astr = sb(v->m_vehicleAngle) + ":" + sb(v->m_vehicleElevation) + ":" + sb(v->m_vehicleBanking) + ":" + std::to_string(v->m_angleOfAttack) + ":" + sb(v->m_gunnerAngle) + ":" + sb(v->m_vehicleTurretAngle) + ":" + sb(v->m_vehicleElevationSpeedAngle) + ":" + sb(v->m_unknown1dc) + ":" + txt(v->m_altitudeString) + ":" + txt(v->m_speedString);
        std::string vstr = txt(adapter.float_key) + ":" + sb(adapter.float_value) + ":" + sb(rig.framework.freq) + ":" + sb(rig.framework.roll) + ":" + sb(rig.framework.scale) + ":" + sb(rig.framework.interference) + ":" + std::string(ctxt(v->m_vehicleName)) + ":" + std::to_string(v->m_maxClimbSpeed) + ":" + sb(v->m_unknown28c) + ":" + sb(v->m_torque) + ":" + sb(v->m_field1e8) + ":" + ctxt(v->m_torqueString) + ":" + sb(v->m_torqueAngle) + ":" + sb(rig.msg->m_duration) + ":" + std::to_string(hud.mode_set) + ":" + (hud.mode_set_prev ? "1" : "0");
        std::string ostr = join_icons() + ":" + join_ixy(v->m_occupantX) + ":" + join_ixy(v->m_occupantY) + ":" + join_shows() + ":" + join_names() + ":" + join_col(0) + ":" + join_col(1) + ":" + join_col(2);
        auto map_saved = [&]() { HudMap* m = reinterpret_cast<HudMap*>(rig.map_buf); std::string s; for (int i = 0; i != 10; ++i) s += (i ? "," : "") + std::to_string(m->m_field69c[i]); return s; };
        std::string regs; for (int c : events.regs) regs += (regs.empty() ? "" : ",") + std::to_string(c); if (regs.empty()) regs = "-";
        std::string bkstr = std::string(v->m_vehicleIconShow ? "1" : "0") + (v->m_vehicleArmorShow ? "1" : "0") + (v->m_playerHealthShow ? "1" : "0") + ":" + (v->m_playerHealthBlink ? "1" : "0") + (v->m_vehicleArmorBlink ? "1" : "0") + (v->m_playerStaminaBlink ? "1" : "0") + (v->m_nightVisionGaugeBlink ? "1" : "0") + (v->m_vehicleStaminaBlink ? "1" : "0") + ":" + txt(v->m_localKitName) + ":" + std::to_string(rig.whud.lock_state) + ":" + regs;
        auto joinc = [](const std::vector<std::string>& xs) { std::string r; for (const auto& x : xs) r += (r.empty() ? "" : ",") + x; return r.empty() ? std::string("-") : r; };
        std::string initstr = std::to_string(init_occupied) + ":" + std::to_string(init_blinks) + ":" + joinc(init_sys) + ":" + joinc(init_binds);
        std::string gestr = std::string(reinterpret_cast<HudMap*>(rig.map_buf)->m_expandedMap ? "1" : "0") + ":" + std::to_string(reinterpret_cast<HudMap*>(rig.map_buf)->m_zoomLevel) + ":" + map_saved() + ":" + std::to_string(hud.vehicle_type) + ":" + std::to_string(events.post_category) + ":" + std::to_string(events.post_id) + ":" + std::string(events.post_null ? "1" : "0");
        std::printf("vehicle gui=%d a4=%d f170=%d f294=%d killed=%d xh=%d health=%s armor=%s pass=%d turret=%d para=%d f020=%d f01c=%s f018=%s | close=%d%d%d | active=%d%d%d | warnings=%zu:%s | adapter=%d:%d:%s | trace=%s | L=%d %s %s %s %s %s %s %s %s %s %s %s | P=%s %s %s | A=%s:%s:%s,%s,%s,%s,%s,%s,%s,%s:%s:%s:%d:%d | R=%u | PI=%s:%d%d%d:%s:%s:%d%d%d:%s:%s:%d:%s,%s,%s,%s:%s,%s,%s,%s:%s,%s,%s,%s:%d%d%d:%s:%s | EV=%s | GE=%s | BK=%s | IN=%s | VA=%s | V=%s | O=%s\n",
            v->getGuiIndex(), v->m_field0a4, v->m_field170, v->m_field294 ? 1 : 0, v->m_killedState ? 1 : 0, v->m_crossHairMode,
            sb(v->m_playerHealth).c_str(), sb(v->m_vehicleArmor).c_str(), v->m_vehiclePassengersShow ? 1 : 0,
            v->m_turretIconShow ? 1 : 0, v->m_usingParachute ? 1 : 0, v->m_field020 ? 1 : 0,
            sb(v->m_field01c).c_str(), sb(v->m_field018).c_str(),
            v->m_closeToMedic ? 1 : 0, v->m_closeToRepair ? 1 : 0, v->m_closeToAmmo ? 1 : 0,
            ability.heal_active ? 1 : 0, ability.repair_active ? 1 : 0, ability.ammo_active ? 1 : 0,
            v->m_warningSources.size(), warns.c_str(),
            adapter.mine_set ? 1 : 0, adapter.mine_value ? 1 : 0,
            adapter.mine_key.empty() ? "-" : adapter.mine_key.c_str(),
            g_vehicle_trace.empty() ? "-" : g_vehicle_trace.c_str(),
            v->m_field174,
            sb(v->m_field178).c_str(), sb(v->m_field17c).c_str(), sb(v->m_field180).c_str(),
            sb(v->m_field184).c_str(), sb(v->m_field188).c_str(), sb(v->m_field19c).c_str(),
            sb(v->m_field1a0).c_str(), sb(v->m_bottomLeftHealthAlpha).c_str(),
            sb(v->m_bottomLeftVehicleAlpha).c_str(), sb(v->m_bottomLeftHealthFadedAlpha).c_str(),
            sb(v->m_bottomLeftVehicleFadedAlpha).c_str(),
            sb(v->m_playerAngle).c_str(), sb(v->m_playerBanking).c_str(), sb(v->m_playerElevation).c_str(),
            sb(v->m_vehicleArmor).c_str(), txt(v->m_vehicleArmorString).c_str(),
            sb(v->m_vehicleArmorColor[0]).c_str(), sb(v->m_vehicleArmorColor[1]).c_str(),
            sb(v->m_vehicleArmorColor[2]).c_str(), sb(v->m_vehicleArmorColor[3]).c_str(),
            sb(v->m_vehicleSprintColor[0]).c_str(), sb(v->m_vehicleSprintColor[1]).c_str(),
            sb(v->m_vehicleSprintColor[2]).c_str(), sb(v->m_vehicleSprintColor[3]).c_str(),
            sb(v->m_vehicleStamina).c_str(),
            txt(v->m_vehicleIconPath).c_str(),
            v->m_vehicleArmorShow ? 1 : 0, v->m_vehicleStaminaShow ? 1 : 0,
            last_bits,
            sb(v->m_field0bc).c_str(),
            v->m_field244 ? 1 : 0, v->m_field2ac ? 1 : 0, v->m_field293 ? 1 : 0,
            sb(v->m_playerStamina).c_str(), sb(v->m_nightVisionGauge).c_str(),
            v->m_playerStaminaShow ? 1 : 0, v->m_nightVisionGaugeShow ? 1 : 0,
            v->m_playerHealthShow ? 1 : 0,
            txt(v->m_playerHealthString).c_str(),
            txt(hud.localized_key).c_str(), hud.help_id,
            sb(v->m_playerHealthColor[0]).c_str(), sb(v->m_playerHealthColor[1]).c_str(),
            sb(v->m_playerHealthColor[2]).c_str(), sb(v->m_playerHealthColor[3]).c_str(),
            sb(v->m_playerSprintColor[0]).c_str(), sb(v->m_playerSprintColor[1]).c_str(),
            sb(v->m_playerSprintColor[2]).c_str(), sb(v->m_playerSprintColor[3]).c_str(),
            sb(v->m_nightVisionColor[0]).c_str(), sb(v->m_nightVisionColor[1]).c_str(),
            sb(v->m_nightVisionColor[2]).c_str(), sb(v->m_nightVisionColor[3]).c_str(),
            v->m_squadInfoBarShow ? 1 : 0, v->m_showCommanderIcon ? 1 : 0,
            v->m_showSquadIcon ? 1 : 0,
            wtxt(v->m_squadInfoText).c_str(), ctxt(v->m_squadInfoIconPath).c_str(),
            evstr.c_str(), gestr.c_str(), bkstr.c_str(), initstr.c_str(), astr.c_str(), vstr.c_str(), ostr.c_str());
    };
    (void)txt;
    while (std::getline(script, line)) {
        std::istringstream in(line);
        std::string op; in >> op;
        g_vehicle_trace.clear();
        last_bits = 0;
        if (op == "new") {
            dropV(v);
            events.regs.clear();
            v = makeV();
            hud.self = v;
            resetWorld();
        } else if (op == "world") {
            int has, status, kitp, abp, hs, rs, as;
            in >> has >> status >> kitp >> abp >> hs >> rs >> as;
            players.result = has ? reinterpret_cast<world::IPlayer*>(&player) : nullptr;
            logic.status = status;
            hud.kit = kitp ? kit : nullptr;
            setKitAbility(kit, abp ? static_cast<world::IAbilityHudComp*>(&ability) : nullptr);
            ability.heal_sound = hs != 0; ability.repair_sound = rs != 0; ability.ammo_sound = as != 0;
        } else if (op == "adapter") {
            int present; in >> present; rig.adapter_present = present != 0;
        } else if (op == "layout") {
            int f170, f174; unsigned f178, f17c, f180, f184, f188, f19c, f1a0, blh, blv, blhf, blvf, alpha; int ap;
            in >> f170 >> f174 >> f178 >> f17c >> f180 >> f184 >> f188 >> f19c >> f1a0 >> blh >> blv >> blhf >> blvf >> ap >> alpha;
            v->m_field170 = f170; v->m_field174 = f174;
            v->m_field178 = at_bits(f178); v->m_field17c = at_bits(f17c); v->m_field180 = at_bits(f180);
            v->m_field184 = at_bits(f184); v->m_field188 = at_bits(f188); v->m_field19c = at_bits(f19c);
            v->m_field1a0 = at_bits(f1a0);
            v->m_bottomLeftHealthAlpha = at_bits(blh); v->m_bottomLeftVehicleAlpha = at_bits(blv);
            v->m_bottomLeftHealthFadedAlpha = at_bits(blhf); v->m_bottomLeftVehicleFadedAlpha = at_bits(blvf);
            rig.adapter_present = ap != 0; rig.adapter_alpha = at_bits(alpha); adapter.float_value = rig.adapter_alpha;
            HudInformationAdapter* saved_adapter = hud.adapter;
            hud.adapter = rig.adapter_present ? &adapter : nullptr;
            v->updateLayout();
            hud.adapter = saved_adapter;
        } else if (op == "timer") {
            int armed; unsigned elapsed, window, dt;
            in >> armed >> elapsed >> window >> dt;
            v->m_field020 = armed != 0; v->m_field018 = at_bits(elapsed); v->m_field01c = at_bits(window);
            float r = v->advanceOccupantTimer(at_bits(dt));
            last_bits = bits(r);
        } else if (op == "pangles") {
            int has_player, present; unsigned m1, m8, m9, m10;
            in >> has_player >> present >> m1 >> m8 >> m9 >> m10;
            rig.player_camera_present = present != 0;
            world::IPlayer* saved = players.result;
            players.result = has_player ? reinterpret_cast<world::IPlayer*>(&player) : nullptr;
            player.camera = rig.player_camera_present ? reinterpret_cast<world::ICameraObject*>(&rig.camera) : nullptr;
            std::memset(rig.camera.m.m, 0, sizeof(rig.camera.m.m));
            rig.camera.m.m[1] = at_bits(m1); rig.camera.m.m[8] = at_bits(m8);
            rig.camera.m.m[9] = at_bits(m9); rig.camera.m.m[10] = at_bits(m10);
            v->updatePlayerAngles(players.result);
            players.result = saved;
        } else if (op == "varmor") {
            int armor_present, show, stam_show, hud_present; unsigned hp, max, stamina; std::string icon;
            in >> armor_present >> hp >> max >> show >> stam_show >> stamina >> hud_present >> icon;
            fake_init(&rig.vehicle);
            world::IObject* obj = fake_obj(&rig.vehicle);
            rig.armor.hp = at_bits(hp); rig.armor.max = at_bits(max);
            rig.vhud.icon = icon == "-" ? "" : icon;
            object_armor(obj, armor_present ? &rig.armor : nullptr);
            object_vehicle_hud(obj, hud_present ? &rig.vhud : nullptr);
            v->m_vehicleArmorShow = show != 0; v->m_vehicleStaminaShow = stam_show != 0;
            v->m_vehicleStamina = at_bits(stamina);
            v->updateVehicleArmor(obj);
        } else if (op == "warn") {
            int id; in >> id; v->m_warningSources.insert(id);
        } else if (op == "clear") v->clear();
        else if (op == "reset") { int k; in >> k; v->reset(k != 0); }
        else if (op == "medic") { int c; in >> c; v->setCloseToMedic(c != 0); }
        else if (op == "repair") { int c; in >> c; v->setCloseToRepair(c != 0); }
        else if (op == "ammo") { int c; in >> c; v->setCloseToAmmo(c != 0); }
        else if (op == "gui") { g_vehicle_trace += std::to_string(v->getGuiIndex()); }
        else if (op == "set") {
            std::string key, val; in >> key >> val;
            auto b = [&]() { return val != "0"; };
            auto iv = [&]() { return std::stoi(val); };
            auto fl = [&]() { return at_bits((unsigned)std::stoul(val)); };
            if (key == "field0bc") v->m_field0bc = fl();
            else if (key == "field244") v->m_field244 = b();
            else if (key == "field2ac") v->m_field2ac = b();
            else if (key == "field293") v->m_field293 = b();
            else if (key == "player_health") v->m_playerHealth = fl();
            else if (key == "player_stamina") v->m_playerStamina = fl();
            else if (key == "night_vision_gauge") v->m_nightVisionGauge = fl();
            else if (key == "player_health_show") v->m_playerHealthShow = b();
            else if (key == "player_stamina_show") v->m_playerStaminaShow = b();
            else if (key == "night_vision_gauge_show") v->m_nightVisionGaugeShow = b();
            else if (key == "has_player") players.result = b() ? reinterpret_cast<world::IPlayer*>(&player) : nullptr;
            else if (key == "has_soldier") rig.soldier_present = b();
            else if (key == "armor_present") rig.armor_present_flag = b();
            else if (key == "armor_hp") rig.armor.hp = fl();
            else if (key == "armor_max") rig.armor.max = fl();
            else if (key == "kit_present") hud.kit = b() ? kit : nullptr;
            else if (key == "kit_hud_present") rig.kit_hud_present = b();
            else if (key == "pco_present") rig.pco_present = b();
            else if (key == "face_present") rig.face_present = b();
            else if (key == "sprinting") rig.pco.sprinting = b();
            else if (key == "sprint_stamina") rig.pco.stamina = fl();
            else if (key == "can_fire") rig.face.can_fire = b();
            else if (key == "player_commander") player.commander = b();
            else if (key == "player_leader") player.leader = b();
            else if (key == "player_squad") player.squad = iv();
            else if (key == "player_team") player.team = iv();
            else if (key == "player_gasmask") player.gasmask = b();
            else if (key == "player_nv_power") player.nv_power = fl();
            else if (key == "player_alive") player.alive = b();
            else if (key == "hud_commander_shown") rig.hud_commander_shown = hud.commander_shown = b();
            else if (key == "ability_heal_active") ability.heal_active = b();
            else if (key == "ability_repair_active") ability.repair_active = b();
            else if (key == "ability_ammo_active") ability.ammo_active = b();
            else if (key == "ability_present") setKitAbility(kit, b() ? static_cast<world::IAbilityHudComp*>(&ability) : nullptr);
            else if (key == "heal_sound") ability.heal_sound = b();
            else if (key == "repair_sound") ability.repair_sound = b();
            else if (key == "ammo_sound") ability.ammo_sound = b();
            else if (key == "close_to_medic") v->m_closeToMedic = b();
            else if (key == "close_to_repair") v->m_closeToRepair = b();
            else if (key == "close_to_ammo") v->m_closeToAmmo = b();
            else if (key == "vinfo_present") rig.vinfo_present = b();
            else if (key == "is_default_vehicle") rig.is_default_vehicle = b();
            else if (key == "root_pco_present") rig.root_pco_present = b();
            else if (key == "root_hud_name") rig.root_hud_name = val == "-" ? "" : val;
            else if (key == "root_max_climb_speed") rig.root_max_climb_speed = iv();
            else if (key == "arg_has_turret") rig.arg_has_turret = b();
            else if (key == "unknown28c") v->m_unknown28c = fl();
            else if (key == "template_present") rig.template_present = b();
            else if (key == "is_local_player") rig.is_local_player = b();
            else if (key == "display_selection_on_enter") rig.display_selection_on_enter = b();
            else if (key == "messages_present") rig.messages_present = b();
            else if (key == "vehicle_hud_present") rig.vehicle_hud_present = b();
            else if (key == "vehicle_icon") rig.vhud.icon = val == "-" ? "" : val;
            else if (key == "v_armor_present") rig.v_armor_present = b();
            else if (key == "armor_show") v->m_vehicleArmorShow = b();
            else if (key == "stamina_show") v->m_vehicleStaminaShow = b();
            else if (key == "vehicle_stamina") v->m_vehicleStamina = fl();
            else if (key == "field020") v->m_field020 = b();
            else if (key == "field018") v->m_field018 = fl();
            else if (key == "field01c") v->m_field01c = fl();
            else if (key == "vehicle_cid") rig.vehicle_cid = iv();
            else if (key == "has_vehicle") rig.has_vehicle = b();
            else if (key == "parent_present") rig.parent_present = b();
            else if (key == "parent_pco_present") rig.parent_pco_present = b();
            else if (key == "weapon_present") rig.weapon_present = b();
            else if (key == "weapon_flags") rig.weapon_flags = (unsigned)std::stoul(val);
            else if (key == "weapon_hud_present") rig.weapon_hud_present = b();
            else if (key == "wgui_true") rig.whud.gui_true = iv();
            else if (key == "wgui_false") rig.whud.gui_false = iv();
            else if (key == "gui_true") rig.vhud.gui_true = iv();
            else if (key == "gui_false") rig.vhud.gui_false = iv();
            else if (key == "show_info") rig.vhud.info.showInfo = b();
            else if (key == "ducking") rig.pco.ducking = b();
            else if (key == "hud_mode") hud.hud_mode = iv();
            else if (key == "hud_commander_mode") hud.hud_commander_mode = b();
            else if (key == "hud_player_alive") hud.hud_player_alive = b();
            else if (key == "cross_hair_mode") v->m_crossHairMode = iv();
            else if (key == "field170") v->m_field170 = iv();
            else if (key == "map_present") rig.map_present = b();
            else if (key == "overhead_zoom_active") rig.overhead_zoom_active = b();
            else if (key == "framework_present") rig.framework_present = b();
            else if (key == "post_present") rig.post_present = b();
            else if (key == "post_freq") rig.post.info.tvDistortionFreq = fl();
            else if (key == "post_roll") rig.post.info.tvDistortionRoll = fl();
            else if (key == "post_scale") rig.post.info.tvDistortionScale = fl();
            else if (key == "post_interference") rig.post.info.tvInterference = fl();
            else if (key == "cam_present") rig.cam_present = b();
            else if (key == "cam_hud_present") rig.cam_hud_present = b();
            else if (key == "game_present") rig.game_present = b();
            else if (key == "game_demo") rig.game_demo = b();
            else if (key == "use_selection_icons") rig.use_selection_icons = b();
            else if (key == "weapon_display_select") rig.weapon_display_select = b();
            else if (key == "player_overhead_cam") player.overhead_cam = b();
            else if (key == "sea_level") rig.heightmap.sea = fl();
            else if (key == "physics_present") rig.physics_present = b();
            else if (key == "vel_x") rig.physics.vel.x = fl();
            else if (key == "vel_y") rig.physics.vel.y = fl();
            else if (key == "vel_z") rig.physics.vel.z = fl();
            else if (key == "weapon_m8") rig.weapon_m8 = (unsigned)std::stoul(val);
            else if (key == "weapon_m10") rig.weapon_m10 = (unsigned)std::stoul(val);
            else if (key == "max_climb_speed") v->m_maxClimbSpeed = iv();
            else if (key == "unknown1dc") v->m_unknown1dc = fl();
            else if (key == "elevation_speed_angle") v->m_vehicleElevationSpeedAngle = fl();
            else if (key == "warning_present") rig.warning_present = b();
            else if (key == "warning_type") rig.warning.info.warningType = iv();
            else if (key == "warning_state") rig.warning.state = iv();
            else if (key == "warning_icons") rig.warning.icons = val == "-" ? "" : val;
            else if (key == "weapon_cid") rig.weapon_cid = iv();
            else if (key == "parent_cid") rig.parent_cid = iv();
            else if (key == "parent_obj_present") rig.parent_obj_present = b();
            else if (key == "cross_occupant_mode") rig.cross_occupant_mode = iv();
            else if (key == "cross_can") rig.cross_can = iv();
            else if (key == "cross_cannot") rig.cross_cannot = iv();
            else if (key == "cross_timer") rig.cross_timer = (unsigned)std::stoul(val);
            else if (key == "cross_cross") rig.cross_cross = (unsigned)std::stoul(val);
            else if (key == "msg_present") rig.msg_present = b();
            else if (key == "msg_f00") rig.msg_f00 = (unsigned)std::stoul(val);
            else if (key == "msg_f04") rig.msg_f04 = (unsigned)std::stoul(val);
            else if (key == "msg_f08") rig.msg_f08 = (unsigned)std::stoul(val);
            else if (key == "msg_f0c") rig.msg_f0c = (unsigned)std::stoul(val);
            else if (key == "player_from_mode") rig.player_from_mode = iv();
            else if (key == "field0a8") v->m_field0a8 = iv();
            else if (key == "field0ac") v->m_field0ac = iv();
            else if (key == "field0b0") v->m_field0b0 = iv();
            else if (key == "field0b4") v->m_field0b4 = fl();
            else if (key == "field2a4") v->m_field2a4 = fl();
            else if (key == "field2a8") v->m_field2a8 = fl();
            else if (key == "gui_index") v->m_guiIndex = iv();
            else if (key == "map_expanded") reinterpret_cast<HudMap*>(rig.map_buf)->m_expandedMap = b();
            else if (key == "vehicle_type") hud.vehicle_type = iv();
            else if (key == "paint") hud.paint = b();
            else if (key == "local_id") rig.local_id = iv();
            else if (key == "other_id") rig.other_id = iv();
            else if (key == "event_player_mode") rig.event_player_mode = iv();
            else if (key == "player_free_camera") player.free_camera = b();
            else if (key == "heal_tick") player.heal_tick = (unsigned)std::stoul(val);
            else if (key == "ammo_tick") player.ammo_tick = (unsigned)std::stoul(val);
            else if (key == "giving_ability") player.giving_ability = b();
            else if (key == "repairing") player.repairing = b();
            else if (key == "giving_replenish") player.giving_replenish = b();
            else if (key == "tick") dice::hfe::WorldPref::mTickCount = (unsigned)std::stoul(val);
            else if (key == "camera_present") rig.player_camera_present = b();
            else if (key == "camera_view_mode") rig.camera.view_mode = iv();
            else if (key == "cam_m1") rig.camera.m.m[1] = fl();
            else if (key == "cam_m8") rig.camera.m.m[8] = fl();
            else if (key == "cam_m9") rig.camera.m.m[9] = fl();
            else if (key == "cam_m10") rig.camera.m.m[10] = fl();
            else if (key == "bottom_left_vehicle_alpha") v->m_bottomLeftVehicleAlpha = fl();
            else if (key == "bottom_left_health_alpha") v->m_bottomLeftHealthAlpha = fl();
        } else if (op == "seat_clear") {
            for (SeatEntry* se : rig.seats) delete se;
            rig.seats.clear(); rig.pco.pcos.clear();
        } else if (op == "seat_add") {
            int occupied, has_player, is_local, squad, team, ridden, para, has_obj, hud;
            unsigned ix, iy; std::string name;
            in >> occupied >> has_player >> is_local >> name >> squad >> team >> ridden >> para >> has_obj >> hud >> ix >> iy;
            SeatEntry* se = new SeatEntry;
            se->pco.table = pco_table().slots;
            fake_init(&se->obj); fake_init(&se->ridden);
            se->tpl.table = template_table().slots; se->tpl.cid = 12345; se->tpl.name = "tpl";
            se->ridden_tpl.table = template_table().slots;
            se->ridden_tpl.cid = para ? world::CID_ParachuteTemplate : 54321; se->ridden_tpl.name = "ridden";
            se->vhud.table = vehicle_hud_table().slots;
            se->vhud.info.vehicleIconPos.x = at_bits(ix); se->vhud.info.vehicleIconPos.y = at_bits(iy);
            object_vehicle_hud(fake_obj(&se->obj), hud ? &se->vhud : nullptr);
            se->pco.occupied = occupied != 0;
            se->pco.sprinting = false; se->pco.stamina = 0.0f; se->pco.ducking = false;
            se->pco.soldier_face = nullptr; se->pco.iobject = has_obj ? fake_obj(&se->obj) : nullptr;
            se->pco.occupant = has_player ? (is_local ? reinterpret_cast<world::IPlayer*>(&player) : reinterpret_cast<world::IPlayer*>(&se->occupant)) : nullptr;
            if (has_player && !is_local) { se->occupant.name = name == "-" ? "" : name; se->occupant.team = team; se->occupant.squad = squad; se->occupant.alive = true; }
            if (has_player) {
                KitPlayer* occ = is_local ? &player : &se->occupant;
                occ->vehicle = ridden ? fake_obj(&se->ridden) : nullptr;
            }
            if (ridden) fake_template(&se->ridden, &se->ridden_tpl);
            rig.pco.pcos[static_cast<int>(rig.seats.size())] = reinterpret_cast<world::IPlayerControlObject*>(&se->pco);
            rig.seats.push_back(se);
        } else if (op == "sbundle") {
            int idx; unsigned mb, rb; in >> idx >> mb >> rb;
            if (idx >= 0 && idx < (int)rig.seats.size()) {
                SeatEntry* se = rig.seats[idx];
                BundleObj* b = new BundleObj;
                fake_init(&b->obj);
                b->tpl.table = template_table().slots; b->tpl.cid = world::CID_RotationalBundleTemplate;
                b->tpl.maxrot = Vec3{at_bits(mb), 0.0f, 0.0f};
                b->rot = Vec3{at_bits(rb), 0.0f, 0.0f};
                fake_template(&b->obj, reinterpret_cast<TemplateStub*>(&b->tpl));
                object_vtable(fake_obj(&b->obj), bundle_table().slots);
                if (se->bundles.empty()) object_child(fake_obj(&se->obj), fake_obj(&b->obj));
                else object_child(fake_obj(&se->bundles.back()->obj), fake_obj(&b->obj));
                se->bundles.push_back(b);
            }
        } else if (op == "vangles") {
            int present; unsigned m1, m8, m9, m10, m13;
            in >> present >> m1 >> m8 >> m9 >> m10 >> m13;
            configureVehicle();
            std::memset(rig.vehicle.transform.m, 0, sizeof(rig.vehicle.transform.m));
            rig.vehicle.transform.m[1] = at_bits(m1);
            rig.vehicle.transform.m[8] = at_bits(m8);
            rig.vehicle.transform.m[9] = at_bits(m9);
            rig.vehicle.transform.m[10] = at_bits(m10);
            rig.vehicle.transform.m[13] = at_bits(m13);
            std::memset(rig.weapon.transform.m, 0, sizeof(rig.weapon.transform.m));
            rig.weapon.transform.m[8] = at_bits(rig.weapon_m8);
            rig.weapon.transform.m[10] = at_bits(rig.weapon_m10);
            world::heightmapCluster = reinterpret_cast<dice::hfe::IBase*>(&rig.heightmap);
            object_physics(fake_obj(&rig.vehicle), rig.physics_present ? &rig.physics : nullptr);
            v->updateVehicleAngles(present ? fake_obj(&rig.vehicle) : nullptr);
        } else if (op == "vinfo") {
            int present; unsigned delta; in >> present >> delta;
            fake_init(&rig.vehicle);
            world::IObject* obj = fake_obj(&rig.vehicle);
            rig.vinfo_present = present != 0;
            rig.vhud.info.hudName = rig.root_hud_name;
            rig.vhud.info.maxClimbSpeed = rig.root_max_climb_speed;
            rig.vhud.info.hasTurretIcon = rig.arg_has_turret;
            object_armor(obj, rig.v_armor_present ? &rig.armor : nullptr);
            object_vehicle_hud(obj, rig.vehicle_hud_present ? &rig.vhud : nullptr);
            fake_qi(&rig.vehicle, world::IID_IPlayerControlObject, rig.root_pco_present ? &rig.pco : nullptr);
            rig.pco.sprinting = rig.pco.sprinting;
            player.default_vehicle = rig.is_default_vehicle ? obj : nullptr;
            hud.messages = rig.messages_present ? rig.msg : nullptr;
            v->updateVehicleInformation(present ? obj : nullptr, at_bits(delta));
        } else if (op == "soccupied") {
            fake_init(&rig.vehicle);
            world::IObject* obj = fake_obj(&rig.vehicle);
            rig.vtpl.table = template_table().slots; rig.vtpl.cid = 777; rig.vtpl.name = "veh";
            fake_template(&rig.vehicle, rig.template_present ? &rig.vtpl : nullptr);
            rig.vhud.info.displaySelectionOnEnter = rig.display_selection_on_enter;
            object_vehicle_hud(obj, rig.vehicle_hud_present ? &rig.vhud : nullptr);
            fake_qi(&rig.vehicle, world::IID_IPlayerControlObject, rig.root_pco_present ? &rig.pco : nullptr);
            hud.messages = rig.messages_present ? rig.msg : nullptr;
            v->setupOccupiedVehicle(obj, rig.is_local_player);
        } else if (op == "hudmode" || op == "guiindex" || op == "applystate") {
            int mode = 0; if (op == "applystate") in >> mode;
            configureVehicle();
            if (op == "hudmode") v->updateHudMode();
            else if (op == "guiindex") v->updateGuiIndex();
            else v->applyHudState(mode);
        } else if (op == "hud_event") {
            unsigned id; in >> id;
            configureVehicle();
            players.from_id = rig.player_from_mode == 1 ? reinterpret_cast<world::IPlayer*>(&player)
                            : rig.player_from_mode == 2 ? reinterpret_cast<world::IPlayer*>(&rig.other_player) : nullptr;
            if (id == 44) {
                int present; unsigned f00, f04, f08, f0c;
                in >> present >> f00 >> f04 >> f08 >> f0c;
                world::MissileLockMessage msg{f00, (int)f04, f08, f0c};
                v->handleHudEvent(id, nullptr, present ? &msg : nullptr);
            } else if (id == 57 || id == 58) {
                int pid; in >> pid;
                v->handleHudEvent(id, nullptr, &pid);
            } else if (id == 69) {
                int dropped; in >> dropped;
                v->handleHudEvent(id, nullptr, &dropped);
            } else if (id == 79 || id == 80 || id == 81) {
                fake_init(&rig.weapon);
                std::memset(rig.cross_parent_buf, 0, sizeof rig.cross_parent_buf);
                FakeObj* pf = reinterpret_cast<FakeObj*>(rig.cross_parent_buf);
                fake_init(pf);
                std::memset(rig.firearm_buf, 0, sizeof rig.firearm_buf);
                world::GenericFireArmTemplate* ft = reinterpret_cast<world::GenericFireArmTemplate*>(rig.firearm_buf);
                *reinterpret_cast<void***>(ft) = template_table().slots;
                *reinterpret_cast<unsigned*>(rig.firearm_buf + 8) = (unsigned)rig.weapon_cid;
                setWeaponTemplateFields(ft, rig.cross_can, rig.cross_cannot, at_bits(rig.cross_timer), at_bits(rig.cross_cross));
                fake_template(&rig.weapon, reinterpret_cast<TemplateStub*>(ft));
                rig.parent_tpl.table = template_table().slots; rig.parent_tpl.cid = (unsigned)rig.parent_cid; rig.parent_tpl.name = "soldier";
                fake_template(pf, &rig.parent_tpl);
                *reinterpret_cast<void***>(rig.cross_parent_buf + 0x250) = cross_parent_table().slots;
                rig.cross_occupant = rig.cross_occupant_mode == 1 ? reinterpret_cast<world::IPlayer*>(&player)
                                   : rig.cross_occupant_mode == 2 ? reinterpret_cast<world::IPlayer*>(&rig.other_player) : nullptr;
                object_parent(fake_obj(&rig.weapon), rig.parent_obj_present ? fake_obj(pf) : nullptr);
                v->handleHudEvent(id, nullptr, fake_obj(&rig.weapon));
            } else {
                v->handleHudEvent(id, nullptr, nullptr);
            }
        } else if (op == "init") {
            layer.binds.clear(); sys.root.m_children = nullptr;
            g_hudInformationLayer = &layer;
            v->setSystem(&sys);
            (void)v->init();
            init_occupied = v->m_occupiedData ? 1 : 0;
            init_blinks = v->m_blinkManager ? (unsigned)v->m_blinkManager->m_blinkers.size() : 0;
            init_sys.clear();
            collect_registry(sys.root.m_children, "", init_sys);
            std::sort(init_sys.begin(), init_sys.end());
            init_binds = layer.binds;
            std::sort(init_binds.begin(), init_binds.end());
        } else if (op == "update") {
            unsigned dtbits; in >> dtbits;
            configureVehicle();
            v->update(at_bits(dtbits));
        } else if (op == "prox") {
            configureVehicle();
            v->updateProximity(0.0f);
        } else if (op == "map_saved") {
            int idx, val; in >> idx >> val;
            reinterpret_cast<HudMap*>(rig.map_buf)->m_field69c[idx] = val;
        } else if (op == "game_event") {
            unsigned id; in >> id; configureVehicle();
            players.from_id = rig.player_from_mode == 1 ? reinterpret_cast<world::IPlayer*>(&player)
                            : rig.player_from_mode == 2 ? reinterpret_cast<world::IPlayer*>(&rig.other_player) : nullptr;
            player.id = rig.local_id; rig.other_player.id = rig.other_id;
            if (id == 8) {
                int dropped; in >> dropped;
                v->handleGameEvent(id, nullptr, &dropped);
            } else {
                world::IPlayer* p = rig.event_player_mode == 1 ? reinterpret_cast<world::IPlayer*>(&player)
                                  : rig.event_player_mode == 2 ? reinterpret_cast<world::IPlayer*>(&rig.other_player) : nullptr;
                v->handleGameEvent(id, nullptr, p);
            }
        } else if (op == "handle_event") {
            int cat; unsigned id; in >> cat >> id; configureVehicle();
            player.id = rig.local_id; rig.other_player.id = rig.other_id;
            players.from_id = nullptr;
            v->handleEvent(static_cast<EventCategory>(cat), id, nullptr, nullptr);
        } else if (op == "refresh" || op == "postproc") {
            configureVehicle();
            if (op == "refresh") v->refreshVehicle();
            else last_bits = v->updatePostProcessing() ? 1 : 0;
        } else if (op == "canselect") {
            int check; in >> check;
            configureVehicle();
            last_bits = v->canSelectWeapon(check != 0) ? 1 : 0;
        } else if (op == "pinfo") {
            fake_init(&rig.soldier);
            world::IObject* so = rig.soldier_present ? fake_obj(&rig.soldier) : nullptr;
            if (so) object_armor(so, rig.armor_present_flag ? &rig.armor : nullptr);
            if (so) fake_qi(&rig.soldier, world::IID_IPlayerControlObject, rig.pco_present ? &rig.pco : nullptr);
            rig.pco.soldier_face = rig.face_present ? &rig.face : nullptr;
            setKitVehicleHud(kit, rig.kit_hud_present ? reinterpret_cast<world::IObjectComponent*>(&rig.vhud) : nullptr);
            v->updatePlayerInformation(so);
        }
        print();
    }
    dropV(v);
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
