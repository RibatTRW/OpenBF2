// Plays a script of calls on the game's own ControlPoint, SpawnPoint, CombatAreaManager, CombatArea and
// TicketHistory and prints every field after each call. checks/programs/check_rounds plays the same script in
// Blood and must print the same.
//
// Usage: rounds <script>
//
// The managers around them (objects, templates, events, the game status) are stand-ins that report the client:
// `game->queryInterface(IID_IGameServer)` is null, `gameLogic->isServer()` is false, and no object template
// resolves a name, so no flag objects are spawned.
#include <cstdarg>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <unistd.h>

#include "Core/ClassManager.h"
#include "Core/EventManager.h"
#include "Core/Ids.h"
#include "Core/SettingsRepostitory.h"
#include "Core/System.h"
#include "Game/IGame.h"
#include "Game/IGameLogic.h"
#include "Game/SingletonServer.h"
#include "Game/GameLogic/CombatArea.h"
#include "Game/GameLogic/CombatAreaManager.h"
#include "Game/GameLogic/TicketHistory.h"
#include "Game/Objects/Base/Bundle.h"
#include "Game/Objects/Base/BundleTemplate.h"
#include "Game/Objects/Base/SimpleObject.h"
#include "Game/Objects/Base/SimpleObjectTemplate.h"
#include "Game/Objects/ControlPointTemplate.h"
#include "Game/Objects/Game/ControlPoint.h"
#include "Game/Objects/Object.h"
#include "Game/Objects/ObjectTemplate.h"
#include "Game/Objects/SpawnPoint.h"
#include "Game/Objects/SpawnPointTemplate.h"
#include "IO/Network/INetworkable.h"
#include "Physics/IPhysicsNode.h"
#include "Physics/Heightmap.h"
#include "Physics/HeightmapCluster.h"
#include "Physics/IResponsePhysics.h"
#include "Physics/ResponsePhysicsManager.h"
#include "Scene/Object/ICuller.h"
#include "Scene/Object/ObjectManager.h"
#include "Scene/Object/ObjectTypes/Base/ObjectTemplateManager.h"

using namespace dice::hfe;
using namespace dice::hfe::world;

namespace dice { namespace hfe {
extern ClassManager* classManager;
extern SettingsRepostitory* settings;
extern IGameLogic* gameLogic;
extern IGame* game;
INametagManager* SingletonServer::m_iNametagManager;
bool isDedicated() { return false; }
namespace world {
extern ResponsePhysicsManager* responsePhysicsManager;
extern IBase* heightmapCluster;
}
extern IBase* spawnManager;
} }

// SpawnPoint::setAbsolutePosition only marks a spawn group dirty, and no group exists here.
extern "C" void spawn_manager_dirty(int) asm("_ZN4dice3hfe12SpawnManager29makeAverageGroupPositionDirtyEi");
extern "C" void spawn_manager_dirty(int) {}

static int line_number;
static void stopped(int signal)
{
    fprintf(stderr, "the C++ stopped with signal %d at line %d\n", signal, line_number);
    _exit(3);
}

static int64_t nothing() { return 0; }
template <class M> static size_t slot(M method)
{
    ptrdiff_t raw[2];
    static_assert(sizeof method == sizeof raw, "a pointer to a virtual method is two words");
    memcpy(raw, &method, sizeof raw);
    return (raw[0] - 1) / 8;
}
struct Table
{
    void* slots[400];
    Table() { for (void*& s : slots) s = reinterpret_cast<void*>(&nothing); }
    template <class M, class F> Table& on(M method, F* function)
    {
        slots[slot(method)] = reinterpret_cast<void*>(function);
        return *this;
    }
};
struct StandIn { void** table; uint64_t number; IObject* object; float radius; };
static StandIn* stand_in(Table& table, uint64_t number = 0, IObject* object = 0, float radius = 0)
{
    return new StandIn{table.slots, number, object, radius};
}
template <class T> static T* as(StandIn* s) { return reinterpret_cast<T*>(s); }
template <class T> static T* as(Table& t) { return reinterpret_cast<T*>(t.slots); }

static Table class_table, decals, logic, templates_table, response_table, culler_list_table, spawn_table, heightmap_cluster_table, heightmap_table;
static int spots[5], lists_made;
static StandIn* new_list()
{
    culler_list_table.on(&ICuller::createObject, +[](StandIn* s, const Vec3& place, float radius, IObject*) -> CullerObject* {
            ++spots[s->number];
            return reinterpret_cast<CullerObject*>(new StandIn{s->table, s->number, nullptr, radius});
        })
        .on(&ICuller::getNumberOfObjects, +[](StandIn* s) { return spots[s->number]; })
        .on(&ICuller::destroyObject, +[](StandIn* s, CullerObject*) { --spots[s->number]; });
    return stand_in(culler_list_table, lists_made++);
}

static uint32_t bits(float f) { uint32_t n; memcpy(&n, &f, 4); return n; }
static float from_bits(const std::string& s) { uint32_t n = strtoul(s.c_str(), 0, 10); float f; memcpy(&f, &n, 4); return f; }
static std::string B(bool b) { return b ? "1" : "0"; }

static std::vector<ControlPoint*> cps;
static std::vector<SpawnPoint*> sps;
static ControlPointTemplate* cpt;
static SpawnPointTemplate* spt;
static CombatAreaManager* mgr;
static TicketHistory history;

static std::string groups(ControlPoint* cp, int team)
{
    std::vector<SupplyGroup> out;
    if (!cp->getSupplyGroupsNeeded(team, out)) return "-";
    std::string s;
    for (size_t i = 0; i < out.size(); ++i)
        s += (i ? "," : "") + std::to_string(out[i].group) + ":" + B(out[i].needed);
    return s;
}

static std::string dump(const std::string& last)
{
    std::ostringstream o;
    o << "S";
    for (size_t i = 0; i < cps.size(); ++i)
    {
        ControlPoint* cp = cps[i];
        ControlPointTemplate* t = const_cast<ControlPointTemplate*>(cp->m_template);
        o << "\ncp|" << i << "|" << cp->getTeam() << "|" << bits(cp->getTakeOverChangePerSecond()) << "|"
          << bits(cp->m_takeOverChangeTime) << "|" << bits(cp->getTakeOverCounter()) << "|" << B(cp->m_isNeutral) << "|"
          << cp->getFlag() << "|" << cp->getCapturingState() << "|" << B(cp->getAllowCaptureByTeam(1)) << "|"
          << B(cp->getAllowCaptureByTeam(2)) << "|" << bits(cp->m_flagPoleHeight) << "|" << cp->getPlayer() << "|"
          << cp->getControlerId() << "|" << cp->getName() << "|" << t->getControlPointName() << "|"
          << bits(t->getRadius()) << "|" << t->getStartTeam() << "|" << bits(t->getTimeToGetControl()) << "|"
          << bits(t->getTimeToLoseControl()) << "|" << B(t->getDisableIfEnemyInsideRadius()) << "|"
          << B(t->getDisableWhenLosingControl()) << "|" << B(t->getLoseControlWhenEnemyClose()) << "|"
          << B(t->getLoseControlWhenNotClose()) << "|" << B(t->getUnableToChangeTeam()) << "|"
          << t->getMinNrToTakeControl() << "|" << B(t->getIsUnstrategicControlPoint()) << "|" << B(t->getIsHemisphere()) << "|"
          << t->getOnlyTakeableByTeam() << "|" << t->getAreaValueTeam1() << "|" << t->getAreaValueTeam2() << "|"
          << t->getEnemyTicketLossWhenCaptured() << "|" << B(t->getShowOnMinimap()) << "|" << t->getGroupId() << "|"
          << t->m_supplyValueNeeded[0] << "|" << t->m_supplyValueNeeded[1] << "|" << t->m_supplyValue[0] << "|"
          << t->m_supplyValue[1] << "|" << B(t->getHoistFlag()) << "|" << t->getFlagTemplateTeam0() << "|"
          << t->getFlagTemplateTeam1() << "|" << t->getFlagTemplateTeam2() << "|" << bits(t->getHoistMinMax().x) << "|"
          << bits(t->getHoistMinMax().y) << "|" << t->getSignalTriggerId() << "|"
          << bits(t->getRadiusOffset().x) << "|" << bits(t->getRadiusOffset().y) << "|" << bits(t->getRadiusOffset().z) << "|"
          << B(t->getForSoldierOnly()) << "|" << B(t->getHasGreyCapturingState()) << "|" << bits(t->getMinimapNameOffset().x) << "|"
          << bits(t->getMinimapNameOffset().y) << "|sg1:" << groups(cp, 1) << "|sg2:" << groups(cp, 2) << "|"
          << bits(cp->getTimeUntilTakeOver()) << "|" << cp->getAreaValueTeam1() << "|" << cp->getAreaValueTeam2() << "|"
          << B(cp->getAllowCaptureByTeam(0)) << "|" << B(cp->getAllowCaptureByTeam(1)) << "|" << B(cp->getAllowCaptureByTeam(2)) << "|"
          << cp->getName() << "|" << cp->getControlerId();
    }
    for (size_t i = 0; i < sps.size(); ++i)
    {
        SpawnPoint* sp = sps[i];
        const SpawnPointTemplate* t = sp->m_spawnTemplate;
        const Vec3& pos = sp->getAbsolutePosition();
        o << "\nsp|" << i << "|" << bits(sp->m_spawnPreventionDelay) << "|" << sp->m_spawnGroupId << "|"
          << bits(sp->m_lastSpawnTime) << "|" << B(sp->m_active) << "|" << bits(pos.x) << "|" << bits(pos.y) << "|"
          << bits(pos.z) << "|" << bits(sp->m_lastSpawnPosition.x) << "|" << bits(sp->m_lastSpawnPosition.y) << "|"
          << bits(sp->m_lastSpawnPosition.z) << "|" << B(sp->m_overrideEnterOnSpawn) << "|" << B(sp->m_proneOnSpawn) << "|"
          << B(sp->m_bool156) << "|" << B(sp->getAIEnterOnSpawn()) << "|" << B(sp->getEnterOnSpawn()) << "|"
          << B(sp->getOnlyForAI()) << "|" << B(sp->getOnlyForHuman()) << "|" << B(sp->isOccupied(0.0f)) << "|"
          << t->getId() << "|" << bits(t->m_spawnPositionOffset.x) << "|" << bits(t->m_spawnPositionOffset.y) << "|"
          << bits(t->m_spawnPositionOffset.z) << "|" << bits(t->m_spawnPreventionDelay) << "|" << t->m_group << "|"
          << t->m_controlPointId << "|" << B(t->m_active) << "|" << B(t->m_enterOnSpawn) << "|" << B(t->m_aiEnterOnSpawn) << "|"
          << B(t->m_spawnAsParaTroper) << "|" << bits(t->m_minSpawnHeight) << "|" << B(t->m_scatterSpawnPositions) << "|"
          << B(t->m_onlyForHuman) << "|" << B(t->m_onlyForAI) << "|" << B(t->m_allowSpawnCloseToVehicle);
    }
    o << "\ntn|" << history.tickets.size();
    for (const TicketHistory::Ticket& t : history.tickets)
        o << "\ntk|" << t.string0 << "|" << t.string4 << "|" << t.dword8 << "|" << t.dwordC << "|" << t.dword10 << "|"
          << t.pair[0].text << "|" << t.pair[0].value << "|" << t.pair[1].text << "|" << t.pair[1].value;
    long active = -1;
    for (size_t i = 0; i < mgr->m_areas.size(); ++i)
        if (mgr->m_areas[i] == mgr->m_activeArea) active = (long)i;
    o << "\nam|" << mgr->m_areas.size() << "|" << active << "|" << B(mgr->m_useCombatAreas) << "|"
      << bits(mgr->m_defaultTimeAllowedOutside) << "|" << bits(mgr->m_defaultDamage) << "|";
    for (auto& e : mgr->m_vehicleTimers) o << (int)e.first << ":" << bits(e.second) << ";";
    o << "|";
    for (auto& e : mgr->m_vehicleDamage) o << (int)e.first << ":" << bits(e.second) << ";";
    o << "|" << mgr->getActiveCombatAreaName();
    for (size_t i = 0; i < mgr->m_areas.size(); ++i)
    {
        CombatArea* a = mgr->m_areas[i];
        o << "\nar|" << i << "|" << a->m_isPolygon << "|" << bits(a->m_minX) << "|" << bits(a->m_minZ) << "|"
          << bits(a->m_maxX) << "|" << bits(a->m_maxZ) << "|" << a->m_vehicleCategory << "|" << a->m_name << "|"
          << a->m_team << "|" << B(a->m_isExclusion) << "|" << B(a->m_usedByPathFinding) << "|" << a->m_layer << "|";
        for (const Vec2& p : a->m_points) o << bits(p.x) << "," << bits(p.y) << ";";
        std::string cw = a->m_points.size() >= 2 ? B(a->isClockwise()) : "-";
        o << "|" << bits(mgr->calculateCircumferenceSqrs(a)) << "|" << cw;
    }
    o << "\nlast|" << last;
    return o.str();
}

static void run(std::istringstream& in)
{
    std::string op;
    in >> op;
    std::string last;
    if (op == "new")
    {
        cps.clear(); sps.clear();
        history.tickets.clear();
        mgr->reset();
        cpt = new ControlPointTemplate();
        spt = new SpawnPointTemplate();
        WorldPref::resetTickCount(0);
        WorldPref::resetWorldTime(0.0);
    }
    else if (op == "time") { std::string s; in >> s; WorldPref::resetWorldTime(strtod(s.c_str(), 0)); }
    else if (op == "tick") { unsigned t; in >> t; WorldPref::resetTickCount(t); }
    else if (op == "cpt")
    {
        std::string cpname, f0, f1, f2, sr, stg, stl, shmn, shmx, srx, sry, srz, smmx, smmy, s31, s35, s36;
        int start, id, i7, i8, i9, i10, i11, i12, i13, i14, i15, i16, i17, i18, i19, i20, i21, i22, i23, i24, i25;
        cpt = new ControlPointTemplate();
        in >> sr >> start >> cpname >> id >> stg >> stl >> i7 >> i8 >> i9 >> i10 >> i11 >> i12 >> i13 >> i14 >> i15
           >> i16 >> i17 >> i18 >> i19 >> i20 >> i21 >> i22 >> i23 >> i24 >> i25 >> f0 >> f1 >> f2 >> shmn >> shmx >> s31
           >> srx >> sry >> srz >> s35 >> s36 >> smmx >> smmy;
        cpt->setRadius(from_bits(sr)); cpt->setStartTeam(start); cpt->setControlPointName(cpname); cpt->setControlPointId(id);
        cpt->setTimeToGetControl(from_bits(stg)); cpt->setTimeToLoseControl(from_bits(stl));
        cpt->setDisableIfEnemyInsideRadius(i7 != 0); cpt->setDisableWhenLosingControl(i8 != 0);
        cpt->setLoseControlWhenEnemyClose(i9 != 0); cpt->setLoseControlWhenNotClose(i10 != 0);
        cpt->setUnableToChangeTeam(i11 != 0); cpt->setMinNrToTakeControl(i12); cpt->setIsUnstrategicControlPoint(i13 != 0);
        cpt->setIsHemisphere(i14 != 0); cpt->setOnlyTakeableByTeam(i15);
        cpt->setAreaValueTeam1(i16); cpt->setAreaValueTeam2(i17); cpt->setEnemyTicketLossWhenCaptured(i18);
        cpt->setShowOnMinimap(i19 != 0); cpt->setGroupId(i20);
        cpt->m_supplyValueNeeded[0] = i21; cpt->m_supplyValueNeeded[1] = i22;
        cpt->m_supplyValue[0] = i23; cpt->m_supplyValue[1] = i24;
        cpt->setHoistFlag(i25 != 0); cpt->setFlagTemplateTeam0(f0); cpt->setFlagTemplateTeam1(f1); cpt->setFlagTemplateTeam2(f2);
        Vec2 hm; hm.x = from_bits(shmn); hm.y = from_bits(shmx); cpt->setHoistMinMax(hm);
        cpt->setSignalTriggerId(atoi(s31.c_str()));
        Vec3 ro; ro.x = from_bits(srx); ro.y = from_bits(sry); ro.z = from_bits(srz); cpt->setRadiusOffset(ro);
        cpt->setForSoldierOnly(atoi(s35.c_str()) != 0); cpt->setHasGreyCapturingState(atoi(s36.c_str()) != 0);
        Vec2 mm; mm.x = from_bits(smmx); mm.y = from_bits(smmy); cpt->setMinimapNameOffset(mm);
    }
    else if (op == "cpsupply")
    {
        int team, group, needed; in >> team >> group >> needed;
        cpt->addSupplyGroupNeeded(team, group, needed != 0);
    }
    else if (op == "cpadd")
    {
        std::string name; in >> name;
        cpt->setName(name);
        ControlPoint* cp = new ControlPoint(cpt);
        cp->addFlags();
        cps.push_back(cp);
    }
    else if (op == "cpaddflags") { unsigned i; in >> i; cps[i]->addFlags(); }
    else if (op == "cpteam") { unsigned i; int team; in >> i >> team; cps[i]->setTeam((unsigned)team); }
    else if (op == "cpflag") { unsigned i; int team, raise; in >> i >> team >> raise; cps[i]->setFlag(team, raise != 0); }
    else if (op == "cprate") { unsigned i; std::string s; in >> i >> s; cps[i]->setTakeOverChangePerSecond(from_bits(s)); }
    else if (op == "cpreset") { unsigned i; in >> i; cps[i]->reset(); }
    else if (op == "cpupdate") { unsigned i; std::string s; in >> i >> s; cps[i]->handleUpdate(from_bits(s), 0); }
    else if (op == "cpstate") { unsigned i; int v; in >> i >> v; cps[i]->setCapturingState(v); }
    else if (op == "cpplayer") { unsigned i; int v; in >> i >> v; cps[i]->setPlayer(v); }
    else if (op == "cpallow") { unsigned i; int team, allow; in >> i >> team >> allow; cps[i]->setAllowCaptureByTeam(team, allow != 0); }
    else if (op == "spt")
    {
        std::string sid, sx, sy, sz, sd, sgroup, scp, smin;
        int active, enter, ai, para, scatter, onlyH, onlyAI, close;
        in >> sid >> sx >> sy >> sz >> sd >> sgroup >> scp >> active >> enter >> ai >> para >> smin >> scatter >> onlyH >> onlyAI >> close;
        spt = new SpawnPointTemplate();
        spt->setId(strtoul(sid.c_str(), 0, 10));
        Vec3 off; off.x = from_bits(sx); off.y = from_bits(sy); off.z = from_bits(sz);
        spt->m_spawnPositionOffset = off;
        spt->m_spawnPreventionDelay = from_bits(sd);
        spt->m_group = strtoul(sgroup.c_str(), 0, 10);
        spt->m_controlPointId = strtoul(scp.c_str(), 0, 10);
        spt->m_active = active != 0; spt->m_enterOnSpawn = enter != 0; spt->m_aiEnterOnSpawn = ai != 0;
        spt->m_spawnAsParaTroper = para != 0; spt->m_minSpawnHeight = from_bits(smin);
        spt->m_scatterSpawnPositions = scatter != 0; spt->m_onlyForHuman = onlyH != 0; spt->m_onlyForAI = onlyAI != 0;
        spt->m_allowSpawnCloseToVehicle = close != 0;
    }
    else if (op == "spadd") { sps.push_back(new SpawnPoint(spt)); }
    else if (op == "spactive") { unsigned i; int v; in >> i >> v; sps[i]->setActive(v != 0); }
    else if (op == "spoverride") { unsigned i; int v; in >> i >> v; sps[i]->setOverrideEnterOnSpawn(v != 0); }
    else if (op == "spprone") { unsigned i; int v; in >> i >> v; sps[i]->setProneOnSpawn(v != 0); }
    else if (op == "spgroup") { unsigned i; int v; in >> i >> v; sps[i]->setSpawnGroupId(v); }
    else if (op == "sppos")
    {
        unsigned i; std::string sx, sy, sz; in >> i >> sx >> sy >> sz;
        Vec3 p; p.x = from_bits(sx); p.y = from_bits(sy); p.z = from_bits(sz);
        sps[i]->setAbsolutePosition(p);
    }
    else if (op == "spposget")
    {
        unsigned i; int check; in >> i >> check;
        Vec3 out;
        last = sps[i]->getSpawnPosition(out, check != 0) ? "ok" : "none";
    }
    else if (op == "sprotget")
    {
        unsigned i; in >> i;
        const Vec3& r = sps[i]->getSpawnRotation();
        last = std::to_string(bits(r.x)) + "," + std::to_string(bits(r.y)) + "," + std::to_string(bits(r.z));
    }
    else if (op == "tclear") { history.tickets.clear(); last = "ok"; }
    else if (op == "tadd")
    {
        TicketHistory::Ticket t;
        in >> t.string0 >> t.string4 >> t.dword8 >> t.dwordC >> t.dword10 >> t.pair[0].text >> t.pair[0].value
           >> t.pair[1].text >> t.pair[1].value;
        history.tickets.push_back(t);
        last = "ok";
    }
    else if (op == "areaadd") { std::string name; in >> name; mgr->createCombatArea(name); last = "ok"; }
    else if (op == "areaactive")
    {
        std::string name; in >> name;
        CombatArea* a = mgr->setActiveCombatArea(name);
        if (!a) last = "none";
        else
        {
            last = "?";
            for (size_t i = 0; i < mgr->m_areas.size(); ++i) if (mgr->m_areas[i] == a) last = std::to_string(i);
        }
    }
    else if (op == "areadelete") { mgr->deleteActiveCombatArea(); last = "ok"; }
    else if (op == "areaset")
    {
        unsigned i; int poly, cat, team, excl, path, layer; std::string sx1, sz1, sx2, sz2;
        in >> i >> poly >> sx1 >> sz1 >> sx2 >> sz2 >> cat >> team >> excl >> path >> layer;
        CombatArea* a = mgr->m_areas[i];
        a->m_isPolygon = poly; a->m_minX = from_bits(sx1); a->m_minZ = from_bits(sz1);
        a->m_maxX = from_bits(sx2); a->m_maxZ = from_bits(sz2); a->m_vehicleCategory = cat; a->m_team = team;
        a->m_isExclusion = excl != 0; a->m_usedByPathFinding = path != 0; a->m_layer = layer;
        last = "ok";
    }
    else if (op == "areapoint")
    {
        unsigned i; std::string sx, sz; in >> i >> sx >> sz;
        Vec2 p; p.x = from_bits(sx); p.y = from_bits(sz);
        mgr->m_areas[i]->m_points.push_back(p);
        last = "ok";
    }
    else if (op == "areadmg") { int cat; std::string s; in >> cat >> s; mgr->addVehicleDamage((VehicleCategory)cat, from_bits(s)); last = "ok"; }
    else if (op == "areatimer") { int cat; std::string s; in >> cat >> s; mgr->addVehicleTimer((VehicleCategory)cat, from_bits(s)); last = "ok"; }
    else if (op == "areaquery")
    {
        unsigned i; std::string sx, sz; in >> i >> sx >> sz;
        Vec3 p; p.x = from_bits(sx); p.y = 0.0f; p.z = from_bits(sz);
        CombatArea* a = mgr->m_areas[i];
        bool hit = a->m_isPolygon ? a->checkPositionPolygon(p) : a->checkPositionRect(p);
        last = B(hit);
    }
    else if (op == "areacirc") { unsigned i; in >> i; last = std::to_string(bits(mgr->calculateCircumferenceSqrs(mgr->m_areas[i]))); }
    else if (op == "areaclose") { unsigned i; in >> i; last = B(mgr->m_areas[i]->isClockwise()); }
    else if (op == "areareset") { mgr->reset(); last = "ok"; }
    else if (op == "areaai")
    {
        std::string list, sx, sz; in >> list >> sx >> sz;
        Vec3 p; p.x = from_bits(sx); p.y = 0.0f; p.z = from_bits(sz);
        std::vector<CombatArea*> borrowed;
        size_t at = 0;
        while (at < list.size())
        {
            size_t comma = list.find(',', at);
            if (comma == std::string::npos) comma = list.size();
            if (comma > at) borrowed.push_back(mgr->m_areas[strtoul(list.substr(at, comma - at).c_str(), 0, 10)]);
            at = comma + 1;
        }
        last = B(mgr->isAiPositionInside(p, borrowed));
    }
    else if (op == "areaailist")
    {
        std::vector<CombatArea*> out;
        bool one = mgr->getAiCombatAreas(out);
        std::string s;
        for (size_t i = 0; i < out.size(); ++i)
        {
            if (i) s += ",";
            for (size_t j = 0; j < mgr->m_areas.size(); ++j) if (mgr->m_areas[j] == out[i]) s += std::to_string(j);
        }
        last = s + "|" + B(one);
    }
    else
    {
        fprintf(stderr, "what is %s\n", op.c_str());
        exit(2);
    }
    printf("%s\n", dump(last).c_str());
    fflush(stdout);
}

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    std::signal(SIGABRT, stopped);
    std::signal(SIGSEGV, stopped);

    class_table.on(static_cast<IBase* (ClassManager::*)(unsigned, unsigned, IBase*)>(&ClassManager::createInstance),
                   +[](void*, unsigned, unsigned, IBase*) -> IBase* { return reinterpret_cast<IBase*>(new_list()); })
        .on(&ClassManager::getSingleton, +[](void*, const std::string&) { return stand_in(decals); });
    classManager = as<ClassManager>(stand_in(class_table));
    logic.on(&IGameLogic::getTeamFlag, +[](void*, int) -> const std::string& { static const std::string empty; return empty; });
    gameLogic = as<IGameLogic>(stand_in(logic));
    game = as<IGame>(stand_in(logic));  // every slot returns 0, including queryInterface(IID_IGameServer)
    templates_table.on(static_cast<IObjectTemplate* (ObjectTemplateManager::*)(const std::string&) const>(&ObjectTemplateManager::getTemplate),
                       +[](void*, const std::string&) -> IObjectTemplate* { return nullptr; });
    objectTemplateManager = as<ObjectTemplateManager>(stand_in(templates_table));
    responsePhysicsManager = as<ResponsePhysicsManager>(stand_in(response_table));
    spawnManager = reinterpret_cast<IBase*>(stand_in(spawn_table));
    heightmap_table.on(&world::IHeightmap::getSize, +[](void*, int& x, int& z) { x = 100; z = 100; });
    heightmap_cluster_table.on(&world::IHeightmapCluster::getPrimaryHeightmap,
                               +[](void*) -> world::IHeightmap* { return reinterpret_cast<world::IHeightmap*>(stand_in(heightmap_table)); });
    heightmapCluster = reinterpret_cast<IBase*>(stand_in(heightmap_cluster_table));
    SingletonServer::m_iNametagManager = nullptr;

    eventManager = new EventManager();
    settings = new SettingsRepostitory();
    objectManager = Object::mObjectManager = new ObjectManager();
    mgr = new CombatAreaManager();
    cpt = new ControlPointTemplate();
    spt = new SpawnPointTemplate();

    std::ifstream script(argv[1]);
    std::string line;
    while (std::getline(script, line))
    {
        ++line_number;
        std::istringstream in(line);
        run(in);
    }
    return 0;
}
