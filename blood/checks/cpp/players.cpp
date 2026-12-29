// Plays a script of steps against the game's own Player, PlayerManager, ScoreManager, squad classes and the server's
// events about players, as the client runs them, and prints what they called and every field that changed.
// checks/programs/check_players plays the same script in Blood and must print the same.
//
// Usage: players <script>
//
// What the players call (votes, voice, name tags, cameras, weapons, the display) are stand-ins that write down each call.
// A stand-in is a table of functions that do nothing but for the slots set below.
#include <cstdarg>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <unistd.h>

#include "Core/ClassManager.h"
#include "Core/EventManager.h"
#include "Core/Ids.h"
#include "Core/SettingsRepostitory.h"
#include "Core/System.h"
#include "Game/Common/ClientVoteManager.h"
#include "Game/Common/IClientConnection.h"
#include "Game/GameEvents/ChangePlayerNameEvent.h"
#include "Game/GameEvents/ChangeSquadNameEvent.h"
#include "Game/GameEvents/CommanderEvent.h"
#include "Game/GameEvents/CreatePlayerEvent.h"
#include "Game/GameEvents/DestroyPlayerEvent.h"
#include "Game/GameEvents/FixPlayerTeamEvent.h"
#include "Game/GameEvents/InviteEvent.h"
#include "Game/GameEvents/IssueSquadOrderEvent.h"
#include "Game/GameEvents/JoinSquadEvent.h"
#include "Game/GameEvents/LeaveSquadEvent.h"
#include "Game/GameEvents/MedalEvent.h"
#include "Game/GameEvents/RankEvent.h"
#include "Game/GameEvents/SetAcceptOrderEvent.h"
#include "Game/GameEvents/SetPrivateSquadEvent.h"
#include "Game/GameEvents/SetSquadLeaderEvent.h"
#include "Game/GameEvents/UnlockEvent.h"
#include "Game/GameEvents/VerifyPlayerTeamEvent.h"
#include "Game/GameEvents/VoipOnOffEvent.h"
#include "Game/GameEvents/VoipPlayerMuteEvent.h"
#include "Game/GameLogic/Player.h"
#include "Game/GameLogic/PlayerVOHelp.h"
#include "Game/GameLogic/ScoreSystem/ScoreManager.h"
#include "Game/GameLogic/SquadManager/ClientSquadManager.h"
#include "Game/GameLogic/SquadManager/Squad.h"
#include "Game/GameLogic/SquadManager/Team.h"
#include "Game/GameLogic/SpawnSystem/SpawnManager.h"
#include "Game/GameServer/ServerInfo.h"
#include "Game/IGame.h"
#include "Game/IGameClient.h"
#include "Game/IGameLogic.h"
#include "Game/Objects/Fx/PersistentExplosionEffectManager.h"
#include "Game/Objects/Game/KitTemplate.h"
#include "Game/Objects/Game/OrderMarker.h"
#include "Game/Objects/Game/Soldier.h"
#include "Game/Objects/Game/SoldierTemplate.h"
#include "Game/Objects/ICameraObject.h"
#include "Game/Objects/IWeaponObject.h"
#include "Game/Main/BF2ClientSeams.h"
#include "Game/Python/PythonHost.h"
#include "Game/Python/PyRef.h"
#include "Game/SingletonServer.h"
#include "Game/VoipClient/BF2VoipClient.h"
#include "IO/BitStream.h"
#include "IO/Network/NetworkManager.h"
#include "Menu/BF2HudManager.h"
#include "RendMisc/IRenderer.h"
#include "Scene/Object/ObjectTypes/Base/ObjectTemplateManager.h"
#include "Scene/Object/ObjectTypes/Game/IPlayerControlObject.h"
#include "Scene/Object/PlayerManager.h"
#include "Scene/Object/PlayerScoreData.h"
#include "Sound/BfSound.h"

using namespace dice::hfe;
using namespace dice::hfe::world;
using std::string;
using std::vector;
typedef dice::hfe::Player Person;

static vector<string> out, sent, later;
static ScoreManager* scores;
static int line_number;

static string text(const char* format, ...)
{
    char buffer[600];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof buffer, format, args);
    va_end(args);
    return buffer;
}
static void note(const string& what, long number) { out.push_back(what + std::to_string(number)); }
static uint32_t bits(float f) { uint32_t n; memcpy(&n, &f, 4); return n; }
static unsigned long bits(double f) { unsigned long n; memcpy(&n, &f, 8); return n; }

// Stand-ins.

static int64_t nothing() { return 0; }

template <class M> static ptrdiff_t part(M method, int which)
{
    ptrdiff_t raw[2];
    static_assert(sizeof method == sizeof raw, "a pointer to a virtual method is two words");
    memcpy(raw, &method, sizeof raw);
    return which ? raw[1] : (raw[0] - 1) / 8;
}
struct Table
{
    void* slots[500];
    Table() { for (void*& s : slots) s = reinterpret_cast<void*>(&nothing); }
    template <class M, class F> Table& on(M method, F* function)
    {
        if (part(method, 0) < 0 || part(method, 0) >= 500) abort();  // not a virtual method
        slots[part(method, 0)] = reinterpret_cast<void*>(function);
        return *this;
    }
};
struct StandIn { void** table; long number; StandIn* other; };
static StandIn* stand_in(Table& table, long number = 0, StandIn* other = 0) { return new StandIn{table.slots, number, other}; }
template <class T> static T* as(StandIn* s) { return reinterpret_cast<T*>(s); }

namespace dice { namespace hfe {
extern ClassManager* classManager;
extern SettingsRepostitory* settings;
extern IGameLogic* gameLogic;
extern IBase* squadManager;
extern IBase* spawnManager;
IBase* g_renderer;
INametagManager* SingletonServer::m_iNametagManager;
BF2VoipClient* bf2VoipClient;
ServerInfo* serverInfo;
IBfSound* g_bfSound;
BF2Render* g_bf2Render;
hud::BF2HudManager* hudManager;
bool isDedicated() { return false; }

ClientVoteManager* ClientVoteManager::getInstance() { return 0; }
void ClientVoteManager::requestStateUpdate(int player) { note("votes ", player); }
PlayerVOHelp::PlayerVOHelp() {}
void PlayerVOHelp::enable(bool) {}
void PlayerVOHelp::disableMessage(int, bool) {}
void PlayerVOHelp::loadPlayed() {}
void PlayerVOHelp::update(float) { note("help ", 0); }
// The colours of night vision and the mask on the screen belong to other parts.
void Player::setVisualNightVision(bool) {}
void Player::setGasMaskHudItem(bool) {}

namespace world {
CPersistentExplosionEffectManager::CPersistentExplosionEffectManager() {}
CPersistentExplosionEffectManager::~CPersistentExplosionEffectManager() {}
void CPersistentExplosionEffectManager::handleObject(IPlayer*) {}
void CPersistentExplosionEffectManager::updateExplosionEffects(float) {}
void CPersistentExplosionEffectManager::killAllEffects() {}
static std::map<const OrderMarker*, SquadOrder> marked;
OrderMarker::OrderMarker(SquadOrder& order, int) { marked[this] = order; }
OrderMarker::~OrderMarker() { marked.erase(this); }
}
namespace python {
PyRef::~PyRef() {}
PyRef buildArgs(const int&, world::IPlayer* const&, world::IPlayer* const&) { return PyRef(); }
PyRef buildArgs(Team* const&, world::IPlayer* const&, world::IPlayer* const&) { return PyRef(); }
void PythonHost::handleEvent(ScriptEvent, PyObject*) {}
}
python::PythonHost* pythonHost() { return 0; }
} }

static bool in_play, level_loaded, night, demo;
static double clock_now;

static Person* who(int number) { return static_cast<Person*>(playerManager->getPlayerFromId(number)); }

// A player's body, camera and weapon. The number is the player's.
struct Body { alignas(16) char soldier[sizeof(Soldier)]; long number; StandIn* chair; };
static WeakPtr<IObject>::Ctrl* body(int number)
{
    static Table object, seat, camera, weapon_object, weapon, soldier_template;
    static bool made;
    if (!made)
    {
        made = true;
        object.on(&IObject::queryInterface, +[](Body* b, unsigned iid) -> void* { return iid == IID_IPlayerControlObject ? b->chair : 0; });
        soldier_template.on(&IObjectTemplate::getClassID, +[](void*) { return unsigned(CID_SoldierTemplate); });
        seat.on(&IPlayerControlObject::getActiveCamera, +[](StandIn* s) { return stand_in(camera, s->number); })
            .on(static_cast<void* (IPlayerControlObject::*)()>(&IPlayerControlObject::getWeapons), +[](StandIn*) {
                static vector<IObject*> one(1);
                return &one;
            })
            .on(&IPlayerControlObject::getActiveWeapon, +[](StandIn* s, int w) { return stand_in(weapon_object, s->number * 10 + w); });
        camera.on(&ICameraObject::setViewMode, +[](StandIn* s, CameraViewMode mode, IObject*, bool) { note(text("view %d ", int(mode)), s->number); return true; });
        weapon_object.on(&IObject::queryInterface, +[](StandIn* s, unsigned iid) { return iid == IID_IWeaponObject ? stand_in(weapon, s->number) : 0; });
        weapon.on(&IWeaponObject::setAmmoInMag, +[](StandIn* s, unsigned, int n) { out.push_back(text("weapon %ld %d", s->number % 10, n)); })
            .on(&IWeaponObject::setFireRate, +[](StandIn*, FireRate n) { out.back() += text(" %d", int(n)); })
            .on(&IWeaponObject::getUsesHeat, +[](StandIn*) { return true; })
            .on(&IWeaponObject::setHeat, +[](StandIn*, float f) { out.back() += text(" %u", bits(f)); })
            .on(&IWeaponObject::setCurrentNrOfMags, +[](StandIn*, int n) { out.back() += text(" %d", n); })
            .on(&IWeaponObject::setFlags, +[](StandIn* s, unsigned n) { out.back() += text(" %u %ld", n, s->number / 10); });
    }
    StandIn* const chair = stand_in(seat, number);
    // The mask slows the soldier down, which the C++ writes into the Soldier itself.
    static SoldierTemplate* const kind = static_cast<SoldierTemplate*>(calloc(1, sizeof(SoldierTemplate)));
    kind->m_gasMaskSprintFactor = 2;
    *reinterpret_cast<void**>(kind) = soldier_template.slots;
    Body* const b = static_cast<Body*>(calloc(1, sizeof(Body)));
    b->number = number;
    b->chair = chair;
    *reinterpret_cast<void**>(b) = object.slots;
    Soldier* const s = reinterpret_cast<Soldier*>(b);
    s->m_soldierTemplate = kind;
    static Table second;
    for (Table* t : {&object, &second}) t->on(&Soldier::setSprintStaminaDissipationFactor, +[](void*, float f) { note("mask ", f == 2); });
    if (const ptrdiff_t at = part(&Soldier::setSprintStaminaDissipationFactor, 1)) *reinterpret_cast<void**>(b->soldier + at) = second.slots;
    IObject* const o = reinterpret_cast<IObject*>(b);
    o->m_template = reinterpret_cast<const IObjectTemplate*>(kind);
    return new WeakPtr<IObject>::Ctrl{1000, o};
}
static WeakPtr<IObject>::Ctrl* free_camera(int number)
{
    static Table object, seat, camera;
    object.on(&IObject::queryInterface, +[](StandIn* s, unsigned iid) -> void* { return iid == IID_IPlayerControlObject ? s->other : 0; });
    seat.on(&IPlayerControlObject::getActiveCamera, +[](StandIn* s) { return stand_in(camera, s->number); });
    camera.on(&ICameraObject::setViewMode, +[](StandIn* s, CameraViewMode mode, IObject*, bool start) {
        note(start ? string("free camera ") : text("view %d ", int(mode)), s->number);
        return true;
    });
    return new WeakPtr<IObject>::Ctrl{1000, as<IObject>(stand_in(object, number, stand_in(seat, number)))};
}
static void sit(Person* p)
{
    p->m_vehicleWeak = p->m_defaultVehicleWeak = body(p->getId());
    p->m_freeCameraWeak = free_camera(p->getId());
}

// The commander's camera, which each team has.
static IObject* overhead()
{
    static Table object, camera;
    object.on(&IObject::queryInterface, +[](StandIn*, unsigned iid) { return iid == IID_ICameraObject ? stand_in(camera) : 0; });
    camera.on(&ICameraObject::getActiveFOV, +[](StandIn*) { return 1.0f; })
        .on(&ICameraObject::setViewMode, +[](StandIn*, CameraViewMode mode, IObject*, bool) {
            note(text("view %d ", int(mode)), playerManager->getLocalHumanPlayer()->getId());
            return true;
        });
    return as<IObject>(stand_in(object));
}

// What the client tells the server.
static string show(const SquadOrder& o)
{
    string s = text("%d %u %d", o.orderId, o.targetNetId, o.flag2C);
    for (const Vec3& p : o.points) s += text(" %u,%u,%u", bits(p.x), bits(p.y), bits(p.z));
    return s;
}
static void send(void*, unsigned to, GameEvent* event)
{
    if (to != 0xFFFFFFFFu) abort();
#define SENT(Type, ...) if (Type* e = dynamic_cast<Type*>(event)) { sent.push_back(text(__VA_ARGS__)); return; }
    SENT(VerifyPlayerTeamEvent, "say team %d %d %d %d", e->m_playerId, e->m_playerTeamId, e->m_localPlayerId, e->m_localPlayerTeamId)
    SENT(VoipOnOffEvent, "say voice %d %d", e->m_playerId, e->m_voipEnabled)
    SENT(LeaveSquadEvent, "say leave %d %d %d %d", e->m_team, e->m_squadId, e->m_playerId, e->m_clearInvite)
    SENT(SetSquadLeaderEvent, "say leader %d %d %d", e->m_team, e->m_squadId, e->m_playerId)
    SENT(JoinSquadEvent, "say join %d %d %d", e->m_team, e->m_squadId, e->m_playerId)
    SENT(InviteEvent, "say invite %d %d %d %d", e->m_team, e->m_squadId, e->m_playerId, e->m_invited)
    SENT(ChangeSquadNameEvent, "say name %d %d %d %s", e->m_team, e->m_squadId, e->m_playerId, e->m_name)
    SENT(SetPrivateSquadEvent, "say private %d %d %d", e->m_team, e->m_squadId, e->m_isPrivate)
    SENT(SetAcceptOrderEvent, "say accept %d %d %d %d %d", e->m_team, e->m_squadId, e->m_isAccepted, e->m_orderType, e->m_squadOrderType)
    SENT(CommanderEvent, "say commander %d %d %d", e->m_commanderEventId, e->m_teamId, e->m_playerId)
    if (IssueSquadOrderEvent* e = dynamic_cast<IssueSquadOrderEvent*>(event))
    {
        SquadOrder o;
        o.orderId = e->m_orderId;
        o.targetNetId = e->m_targetNetId;
        o.flag2C = e->m_flag37;
        for (int i = 0; i < 3; ++i) o.points[i] = e->m_points[i];
        sent.push_back(text("say order %d %d %d ", e->m_teamId, e->m_squadId, e->m_orderType) + show(o));
        return;
    }
    abort();
}
// Told at once unless there is a delay. The last number is the listener's: the category again.
static unsigned post(void*, EventCategory category, unsigned id, void* data, float delay)
{
    const int* const n = static_cast<int*>(data);
    if (delay > 0) { later.push_back(text("later %d %u %u", int(category), id, bits(delay))); return 0; }
    string about = "nothing 0";
    if (category == ECGameLogic && id == 8) about = text("player %d", n[0]);
    else if (category == ECHud && id == 38) about = text("player %d", static_cast<world::IPlayer*>(data)->getId());
    else if (category == ECHud && id == 39)
    {
        about = text("number %d", n[1]);
        later.push_back(text("medal %d %d %d", n[0], n[1], n[2]));
    }
    else if (category == ECHud && (id == 70 || id == 71)) about = text("number %d", static_cast<TeamScore*>(data)->m_teamId);
    else if (category == ECHud && id == 59) about = text("number %d", n[1]);
    else if (data) abort();
    note(text("event %u ", id) + about + " to ", int(category));
    return 0;
}

// Printing.

static string player_line(Person* p)
{
    const PlayerScoreData& s = *p->m_scoreData;
    const auto sits = [](void* weak) { return weak && static_cast<WeakPtr<IObject>::Ctrl*>(weak)->target != 0; };
    string t = text("p %d %s team=%d,%d,%d,%d,%u bot=%d net=%u in=%d%d con=%d,%lu", p->m_playerId, p->m_playerName.c_str(), p->m_team, p->m_squadId,
                    p->m_isCommander, p->m_isSquadLeader, p->m_squadInviteMask, p->m_isAI, p->m_networkableId, sits(p->m_vehicleWeak),
                    sits(p->m_defaultVehicleWeak), p->m_isConnected, bits(p->m_timeConnected));
    t += text(" score=%d,%d,%d,%u,%d,%d,%d,%d,%d,%d,%d", s.m_score, s.m_field14, s.m_field10, unsigned(s.m_rank), s.m_field08, s.m_field04, s.m_field0C, s.m_field18,
              s.m_field54, s.m_field58, s.m_field5C);
    t += text(" life=%d,%d,%d,%d,%d,%d unlocks=", p->m_isAlive, p->m_isManDown, p->m_manDownAtTick, p->m_spawnAtTick, p->m_spawnGroup, p->m_kit);
    for (auto& levels : p->m_unlockMaps)
        for (int kit = 0; kit < 16; ++kit) t += text(kit ? ",%d" : ";%d", levels.count(kit) ? levels.at(kit) : 0);
    t += text(" ping=%d out=%u flag=%d%d watch=%d", int(p->m_ping), bits(p->m_timeOutSideWorld), p->m_isInsideCP, p->m_flagHolder, p->m_tracePlayerId);
    t += text(" fire=%d%d%d,%d,%d,%d run=%d%d gave=%u,%u medic=%d,%lu mask=%d%d", p->m_field160[0], p->m_field160[1], p->m_field160[2], p->m_field204, p->m_firePressCount,
              p->m_reloadState, p->m_field160[3], p->m_field160[4], p->m_healRepairedAtTick, p->m_gaveAmmoAtTick, p->m_field160[7], bits(p->m_field168),
              p->m_isGasMaskOn, p->m_nightVision);
    t += text(" post=%d%d%d%d%d,%u,%u,%u,%lu,%lu see=%d%d%d%d", p->m_uavIsReady, p->m_satelliteIsReady, p->m_fieldF8, p->m_fieldF9, p->m_fieldFA, unsigned(p->m_fieldFC),
              unsigned(p->m_field100), unsigned(p->m_field104), bits(p->m_lastTimeCommander), bits(p->m_commanderReapplyWaitTime), p->m_freeCameraEnabled,
              p->m_overheadCameraEnabled, p->m_overheadCameraTopDownView, p->m_commanderCamOverhead);
    t += text(" voice=%d%d%d,%lu said=%d,%d,%u check=%d,%d kept=", p->m_voipEnabled, p->m_checkVoip, p->m_isMuted, bits(p->m_lastTalkTime), p->m_radioSpamFlagCount,
              p->m_radioSpamBlockedFlagCount, bits(p->m_radioSpamFilterFlagTimer), p->m_verifyTeamPending, p->m_verifyTeamSendCount);
    t += text("%d,%d", p->m_forceFullUpdate || !p->m_count, p->m_head);
    for (int i = 0; i < 4; ++i)
    {
        const unsigned char* const b = p->m_netUpdateBuffer[i].buff;
        const unsigned* const far = reinterpret_cast<const unsigned*>(b + 56);
        t += text(" %d,%d,%d%d%d%d%d,%u,%u,%u", *reinterpret_cast<const int*>(b + 72), b[49], b[50], b[51], b[52], b[53], b[54], far[0], far[1], far[2]);
    }
    return t;
}
static std::map<string, string> shown;
static void print(const string& what, const string& line) { if (shown[what] != line) { shown[what] = line; out.push_back(line); } }
static void print_all()
{
    PlayerManager* const m = playerManager;
    const auto number_of = [](world::IPlayer* p) { return p ? p->getId() : -1; };
    string s = text("all %d %d:", number_of(m->m_activePlayer), number_of(m->m_localHumanPlayer));
    for (world::IPlayer* p : m->m_players) s += text(" %d", p->getId());
    print("all", s);
    for (world::IPlayer* p : m->m_players) print(text("p%d", p->getId()), player_line(static_cast<Person*>(p)));
    for (int team = 1; team <= 2; ++team)
    {
        const TeamScore& t = *scores->getTeamScore(team);
        s = text("t %d %d %d %d %d ", team, t.m_tickets, t.m_roundsWon, t.m_ticketState, t.m_ticketBleed);
        for (int i = 0; i < 16; ++i) s += text(i ? ",%d" : "%d", t.m_block[i]);
        print(text("t%d", team), s);
    }
    print("result", text("result %d %d", scores->getWinner(), scores->getVictoryType()));
    ClientSquadManager* const squads = static_cast<ClientSquadManager*>(static_cast<ISquadManager*>(squadManager));
    s = text("posts %d %d", squads->m_commanderPlayerId[0], squads->m_commanderPlayerId[1]);
    for (OrderMarker* mark : {squads->m_orderMarker2, squads->m_orderMarker1}) s += mark ? " mark " + show(marked[mark]) : string(" -");
    print("posts", s);
    for (int team = 1; team <= 2; ++team)
        for (int i = 0; i < 10; ++i)
        {
            Squad* const q = squads->getSquad(team, i);
            s = text("s %d %d %s %d %d", team, i, q->m_squadName.c_str(), q->m_leaderPlayerId, q->m_isPrivate);
            s += q->m_hasSquadOrders ? " order " + show(q->m_squadOrders) : string(" -");
            s += q->m_hasCommanderOrders ? " order " + show(q->m_commanderOrders) : string(" -");
            for (int r = 0; r < 4; ++r) s += q->m_hasRequest[r] ? " asks " + show(q->m_requests[r]) : string(" -");
            print(text("s%d,%d", team, i), s);
        }
}

// Playing one step.

typedef vector<string> Words;
static Words split(const string& s)
{
    Words w;
    std::stringstream in(s);
    string word;
    while (std::getline(in, word, ' ')) w.push_back(word);
    return w;
}
static SquadOrder order_at(const Words& w, size_t i)
{
    SquadOrder o;
    o.orderId = atoi(w[i].c_str());
    o.targetNetId = atoi(w[i + 1].c_str());
    o.flag2C = w[i + 2] == "1";
    for (int k = 0; k < 9; ++k)
    {
        const uint32_t n = strtoul(w[i + 3 + k].c_str(), 0, 10);
        memcpy(&(&o.points[k / 3].x)[k % 3], &n, 4);
    }
    return o;
}
static vector<unsigned char> bytes_of(const string& digits)
{
    vector<unsigned char> bytes;
    for (size_t i = 0; i + 1 < digits.size(); i += 2) bytes.push_back(strtoul(digits.substr(i, 2).c_str(), 0, 16));
    return bytes;
}
static void start_again()
{
    shown.clear();
    playerManager = new PlayerManager;
    scores = new ScoreManager;
    scores->init(0);
    io::networkManager = new io::NetworkManager;
    ClientSquadManager* const squads = new ClientSquadManager;
    squadManager = static_cast<ISquadManager*>(squads);
    for (int team = 1; team <= 2; ++team)
        squads->getTeam(team)->m_commanderManager.m_commanderCam.m_ctrl = new WeakPtr<IObject>::Ctrl{1000, overhead()};
    WorldPref::mTickCount = 0;
    WorldPref::resetWorldTime(0);
    clock_now = 0;
    in_play = level_loaded = night = demo = false;
    serverInfo->m_block.radioMaxSpamFlagCount = serverInfo->m_block.radioSpamInterval = 6;
    serverInfo->m_block.radioBlockedDuration = 30;
}

static void run(const Words& w)
{
    const string& op = w[0];
    const auto n = [&](size_t i) { return int(strtoll(w[i].c_str(), 0, 10)); };
#define SKIP_IF(x) if (x) { out.push_back("skip"); return; }
    PlayerManager* const m = playerManager;
    ISquadManager* const squads = static_cast<ISquadManager*>(squadManager);
    if (op == "new") return start_again();
    if (op == "time")
    {
        WorldPref::resetWorldTime(n(2) / 1000.0);
        WorldPref::mTickCount = n(1);
        clock_now = n(3) / 1000.0;
        return;
    }
    if (op == "level") { level_loaded = n(1); return; }
    if (op == "night") { night = n(1); return; }
    if (op == "demo") { demo = n(1); return; }
    if (op == "radio")
    {
        serverInfo->m_block.radioMaxSpamFlagCount = n(1);
        serverInfo->m_block.radioSpamInterval = n(2);
        serverInfo->m_block.radioBlockedDuration = n(3);
        return;
    }
    // The server's events.
    if (op == "created")
    {
        SKIP_IF(who(n(1)) || m->getPlayerFromName(w[2]));
        CreatePlayerEvent e;
        e.m_playerId = n(1);
        strcpy(e.m_playerName, w[2].c_str());
        e.m_teamId = n(3);
        e.m_isAIPlayer = n(4);
        e.m_isRemote = n(5);
        e.m_playerNetId = n(6);
        e.executeClient();
        sit(who(n(1)));
        return;
    }
    if (op == "gone") { DestroyPlayerEvent e(n(1)); e.executeClient(); return; }
    if (op == "renamed") { ChangePlayerNameEvent e(n(1), w[2]); e.executeClient(); return; }
    if (op == "teamfix")
    {
        FixPlayerTeamEvent e;
        e.m_playerId = n(1); e.m_playerTeamId = n(2); e.m_localPlayerId = n(3); e.m_localPlayerTeamId = n(4);
        e.executeClient();
        return;
    }
    if (op == "named") { ChangeSquadNameEvent e(n(1), n(2), 0, w[3]); e.executeClient(); return; }
    if (op == "private") { SetPrivateSquadEvent e(n(1), n(2), n(3)); e.executeClient(); return; }
    if (op == "leader") { SetSquadLeaderEvent e(n(1), n(3), n(2)); e.executeClient(); return; }
    if (op == "accepted") { SetAcceptOrderEvent e(n(1), n(2), n(3), OrderType(n(4)), SquadOrderType(n(5))); e.executeClient(); return; }
    if (op == "order") { SquadOrder o = order_at(w, 4); IssueSquadOrderEvent e(n(1), n(2), &o, OrderType(n(3))); e.executeClient(); return; }
    if (op == "commander") { CommanderEvent e(CommanderEvent::CommanderEventTypes(3), n(1), n(2)); e.executeClient(); return; }
    if (op == "rank") { RankEvent e; e.m_rankType = 1; e.m_playerId = n(1); e.m_newRank = n(2); e.executeClient(); return; }
    if (op == "unlocks")
    {
        SKIP_IF(!who(n(1)));
        UnlockEvent e;
        e.m_playerId = n(1);
        for (int i = 0; i < 14; ++i) e.m_unlocks[i / 7][i % 7] = n(2 + i);
        e.executeClient();
        return;
    }
    if (op == "medal") { MedalEvent e; e.m_field14 = n(1); e.m_medal = n(2); e.m_field10 = n(3); e.executeClient(); return; }
    if (op == "muted") { VoipPlayerMuteEvent e(n(3), n(1), n(2)); e.executeClient(); return; }
    if (op == "voice") { VoipOnOffEvent e(n(1), n(2)); e.executeClient(); return; }
    if (op == "update")
    {
        Person* const p = who(n(1));
        SKIP_IF(!p);
        vector<unsigned char> bytes = bytes_of(w[3]);
        io::BitStream stream(bytes.data(), bytes.size());
        stream.m_highWaterBits = 8 * bytes.size();
        p->setNetUpdate(stream, 0, n(2), 0, 0);
        note("= read ", stream.m_readBitPos);
        return;
    }
    if (op == "tick")
    {
        float dt;
        const uint32_t raw = strtoul(w[1].c_str(), 0, 10);
        memcpy(&dt, &raw, 4);
        in_play = n(2);
        for (world::IPlayer* p : m->m_players) static_cast<Person*>(p)->update(dt);
        return;
    }
    if (op == "squads-reset") return squads->reset();
    if (op == "scores")
    {
        vector<unsigned char> bytes = bytes_of(w[2]);
        io::BitStream stream(bytes.data(), bytes.size());
        stream.m_highWaterBits = 8 * bytes.size();
        scores->setNetUpdate(stream, 0, n(1), 0, 0);
        note("= read ", stream.m_readBitPos);
        return;
    }
    // As EndOfRoundEvent::executeClient does.
    if (op == "result") { scores->forceSetWinner(n(1)); scores->setVictoryType(n(2)); return; }
    // What the player wants.
    if (op == "ask-join") { squads->addToSquad(n(1), n(2), n(3)); return; }
    if (op == "ask-leave") return squads->removeFromSquad(n(1), n(2), n(3), n(4));
    if (op == "ask-invite") return squads->inviteToSquad(n(1), n(2), n(3), n(4), false);
    if (op == "ask-leader") { squads->setSquadLeader(n(1), n(2), n(3), false); return; }
    if (op == "ask-private") return squads->setIsPrivate(n(1), n(2), n(3), false);
    if (op == "ask-name") { note("= named ", squads->setSquadName(n(1), n(2), n(3), w[4], false)); return; }
    if (op == "ask-accept") { squads->setIsAccepted(n(1), n(2), n(3), OrderType(n(4)), SquadOrderType(n(5)), false); return; }
    if (op == "ask-order")
    {
        SquadOrder o = order_at(w, 4);
        if (n(3) == 0) squads->issueSquadOrder(n(1), n(2), o, false);
        if (n(3) == 1) squads->issueCommanderOrder(n(1), n(2), o, false);
        if (n(3) == 2) squads->issueRequest(n(1), n(2), o, false);
        return;
    }
    if (op == "ask-post") return squads->acceptCommander(n(1), n(2));
    if (op == "ask-nopost") return squads->declineCommander(n(1), n(2));
    if (op == "ask-apply") return squads->applyForCommander(n(1), n(2));
    if (op.compare(0, 4, "ask-") == 0)
    {
        SKIP_IF(!m->getLocalHumanPlayer());
        if (op == "ask-resign") return squads->resignCommander(n(1));
        if (op == "ask-soldier") return squads->setCommanderToSoldierMode(n(1));
        if (op == "ask-above") return squads->setCommanderToOverheadCamMode(n(1));
        if (op == "ask-close") return squads->setCommanderOverheadCamZoomMode(n(1), n(2));
    }
    // Questions.
    if (op == "who-leads") { note("= leads ", squads->getSquadLeader(n(1), n(2))); return; }
    if (op == "who-commands") { note("= commands ", squads->getCommander(n(1))); return; }
    if (op == "has-accepted") { note("= accepted ", squads->getSquadInfo(n(1), n(2))->getIsAccepted(SquadOrderType(n(4)), OrderType(n(3)))); return; }
    if (op == "request")
    {
        SquadOrder* const o = squads->getSquadInfo(n(1), n(2))->getRequest(SquadOrderType(n(3)));
        out.push_back(o ? "= request " + show(*o) : string("= request -"));
        return;
    }
    // One player.
    Person* const p = who(n(1));
    SKIP_IF(!p);
    if (op == "sit") return sit(p);
    if (op == "score") { p->m_scoreData->m_field08 = n(2); p->m_scoreData->m_field0C = n(3); return; }
    if (op == "round") return p->reset();
    if (op == "ask")
    {
        out.push_back(text("= is %u %u %d %d %d %d", bits(p->getTimeToSpawn()), bits(p->getManDownTimeLeft()), p->getFiringState(), p->getIsTalking(), p->getMaskSetting(),
                           p->getOverheadCameraTopDownView() && p->getOverheadCameraEnabled() && p->getIsCommander()));
        return;
    }
    if (op == "unlocked")
    {
        note("= chosen ", p->getChosenUnlockLevel(n(2), n(3)));
        if (n(3) > 0) note("= owned ", p->getUnlockLevel(n(2), n(3)));
        return;
    }
    if (op == "spam") { note("= too many ", p->getIsThisASpam(n(2))); return; }
    // As GameClient::stepWorld does for each other player.
    if (op == "fires") { note("= fires ", p->getFiringState()); p->m_field204 = false; return; }
    if (op == "reloads") { note("= reloads ", p->getAndResetReloadState()); return; }
    if (op == "choose") return p->setChosenUnlockLevel(n(2), n(3), n(4));
    if (op != "set") { fprintf(stderr, "line %d: unknown step %s\n", line_number, op.c_str()); exit(2); }
    const string& what = w[2];
    const int v = n(3);
    if (what == "team") p->setTeam(v, n(4));
    if (what == "squad") static_cast<world::IPlayer*>(p)->setSquadId(v);
    if (what == "leader") static_cast<world::IPlayer*>(p)->setIsSquadLeader(v != 0);
    if (what == "commander") static_cast<world::IPlayer*>(p)->setIsCommander(v != 0);
    if (what == "living") p->setIsAlive(v);
    if (what == "down") p->setIsManDown(v);
    if (what == "medic") p->setCallForMedic(v);
    if (what == "connected") p->setIsConnected(v);
    if (what == "flagarea") p->setIsInsideCP(v);
    if (what == "free") p->setFreeCameraEnabled(v);
    if (what == "over") p->setOverheadCameraEnabled(v);
    if (what == "down-view") p->setOverheadCameraTopDownView(v);
    if (what == "above") p->setCommanderCamOverhead(v);
    if (what == "fire") p->setFiringState(v);
    if (what == "mask") p->setMaskSetting(v);
    if (what == "talk") p->setIsTalking(v);
    if (what == "mute") p->setIsMuted(v);
    if (what == "voice") p->setVoipEnabled(v);
    if (what == "forget") p->resetSpamFilter();
}

static void stopped(int signal)
{
    fprintf(stderr, "the C++ stopped with signal %d at line %d\n", signal, line_number);
    for (const string& s : out) fprintf(stderr, "  %s\n", s.c_str());
    _exit(3);
}

int main(int, char** argv)
{
    std::signal(SIGABRT, stopped);
    std::signal(SIGSEGV, stopped);

    static Table class_table, post_table, renderer, logic, names, templates, the_game, client, connection, system, events, voice, spawns, sound, display;
    for (void*& s : post_table.slots) s = reinterpret_cast<void*>(+[](void*, void* fog) { return fog; });
    class_table.on(&ClassManager::getSingleton, +[](void*, const string&) { return stand_in(post_table); });
    classManager = as<ClassManager>(stand_in(class_table));
    // The renderer's view distance tells that the picture straight from above is set up or put back.
    renderer.on(&dx9rend::IRenderer::slot_0x78, +[](void*, float distance) { note("top down ", distance == 500); })
        .on(&dx9rend::IRenderer::slot_0x7C, +[](void*) { return 1.0f; })
        .on(&dx9rend::IRenderer::isExpansionPack, +[](void*) { return night; });
    g_renderer = as<IBase>(stand_in(renderer));
    static Table render;
    g_bf2Render = static_cast<BF2Render*>(calloc(1, sizeof(BF2Render)));
    *reinterpret_cast<void***>(g_bf2Render) = render.slots;
    g_bf2Render->m_renderer = as<dx9rend::IRenderer>(stand_in(renderer));
    logic.on(&IGameLogic::isLevelLoadedXP, +[](void*) { return level_loaded; })
        .on(&IGameLogic::getGameStatus, +[](void*) { return in_play ? 1 : 0; })
        .on(&IGameLogic::isVoipClientRunning, +[](void*) { note("voice asked ", 0); return false; })
        .on(&IGameLogic::getKitTemplate, +[](void*, int, int kit) {
            KitTemplate* const t = static_cast<KitTemplate*>(calloc(1, sizeof(KitTemplate)));
            t->m_creationIndex = kit;
            return t;
        });
    gameLogic = as<IGameLogic>(stand_in(logic));
    objectTemplateManager = as<ObjectTemplateManager>(stand_in(templates));
    names.on(static_cast<bool (INametagManager::*)(world::IPlayer*)>(&INametagManager::addTouchItem), +[](void*, world::IPlayer* p) { note("tag ", p->getId()); return true; });
    SingletonServer::m_iNametagManager = as<INametagManager>(stand_in(names));
    client.on(&IGameClient::getConnection, +[](void*) { return stand_in(connection); })
        .on(static_cast<bool (IGameClient::*)(int)>(&IGameClient::destroyPlayer), +[](void*, int number) {
            // GameClient::destroyPlayer without the vehicle and the chat line.
            Person* const p = who(number);
            if (!p) return false;
            p->m_vehicleWeak = p->m_defaultVehicleWeak = p->m_freeCameraWeak = 0;
            p->disableBlurryVision();
            io::networkManager->removeNetworkable(p->getNetworkable()->m_networkableId);
            playerManager->removePlayer(p);
            shown.erase(text("p%d", number));
            delete p;
            return true;
        });
    the_game.on(&IGame::sendGameEvent, &send)
        .on(&IGame::isPlayingDemo, +[](void*) { return demo; })
        .on(&IGame::sendGameEventIfConnected, &send)
        .on(&IGame::queryInterface, +[](void*, unsigned iid) { return iid == IID_IGameClient ? stand_in(client) : 0; });
    game = as<IGame>(stand_in(the_game));
    system.on(&System::getExactTime, +[](void*) { return clock_now; });
    g_system = as<System>(stand_in(system));
    events.on(static_cast<unsigned (EventManager::*)(EventCategory, unsigned, void*, float)>(&EventManager::postEvent), &post);
    eventManager = as<EventManager>(stand_in(events));
    voice.on(&BF2VoipClient::sendKeepAlive, +[](void*) { note("voice kept ", 0); return true; });
    bf2VoipClient = as<BF2VoipClient>(stand_in(voice));
    spawns.on(&SpawnManager::createDynamicSpawnGroup, +[](void*) { return -1; });
    spawnManager = as<IBase>(stand_in(spawns));
    sound.on(static_cast<void (IBfSound::*)(const string&)>(&IBfSound::playSound), +[](void*, const string& s) { if (s == "S_HeavyBreathing") note("breathing ", 1); })
        .on(static_cast<void (IBfSound::*)(const string&)>(&IBfSound::stopSound), +[](void*, const string& s) { if (s == "S_HeavyBreathing") note("breathing ", 0); });
    g_bfSound = as<IBfSound>(stand_in(sound));
    hudManager = as<hud::BF2HudManager>(stand_in(display));
    settings = new SettingsRepostitory;
    serverInfo = static_cast<ServerInfo*>(calloc(1, sizeof(ServerInfo)));

    std::ifstream script(argv[1]);
    string line;
    while (std::getline(script, line))
    {
        ++line_number;
        out.push_back("> " + line);
        run(split(line));
        out.insert(out.end(), sent.begin(), sent.end());
        out.insert(out.end(), later.begin(), later.end());
        print_all();
        for (const string& s : out) { fputs(s.c_str(), stdout); fputc('\n', stdout); }
        out.clear();
        sent.clear();
        later.clear();
    }
    return 0;
}
