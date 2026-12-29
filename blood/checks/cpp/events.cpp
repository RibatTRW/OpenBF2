// Plays a script of bytes and calls against the game's own event classes, GameEventManager, DataBlockManager, StringManager,
// the descriptions a server sends of itself and its map, and the sums and answers a client proves itself with.
// checks/programs/check_events plays the same script in Blood; checks/parts/events.py compares what both print.
// A field of an event is printed under its name in Blood, a float as f and the hexadecimal digits of its bits, text as s and
// the digits of its bytes.
//
// Usage: events <script>
#include <csetjmp>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <strings.h>
#include <unistd.h>

#include "Core/Debug.h"
#include "Core/EventManager.h"
#include "Core/System.h"
#include "Game/Common/ClientConnection.h"
#include "Game/Common/CreateObjectEvent.h"
#include "Game/Common/DataBlockManager.h"
#include "Game/Common/GameEvent.h"
#include "Game/Common/GameEventManager.h"
#include "Game/Common/SpawnGroupEvents.h"
#include "Game/Common/StringManager.h"
#include "Game/Common/VoteEvent.h"
#include "Game/Objects/Game/AmbientEffectAreaManager.h"
#include "Game/GameEvents/AmbientEffectAreaEvent.h"
#include "Game/GameEvents/ArtilleryEvent.h"
#include "Game/GameEvents/BeginRoundEvent.h"
#include "Game/GameEvents/ChallengeEvent.h"
#include "Game/GameEvents/ChallengeResponseEvent.h"
#include "Game/GameEvents/ChangePlayerNameEvent.h"
#include "Game/GameEvents/ChangeSquadNameEvent.h"
#include "Game/GameEvents/CommanderCamEvent.h"
#include "Game/GameEvents/CommanderEvent.h"
#include "Game/GameEvents/ConnectionTypeEvent.h"
#include "Game/GameEvents/ContentCheckEvent.h"
#include "Game/GameEvents/CreatePlayerEvent.h"
#include "Game/GameEvents/DataBlockEvent.h"
#include "Game/GameEvents/DestroyObjectEvent.h"
#include "Game/GameEvents/DestroyPlayerEvent.h"
#include "Game/GameEvents/DropVehicleEvent.h"
#include "Game/GameEvents/EndOfRoundEvent.h"
#include "Game/GameEvents/EnterVehicleEvent.h"
#include "Game/GameEvents/ExitVehicleEvent.h"
#include "Game/GameEvents/FixPlayerTeamEvent.h"
#include "Game/GameEvents/GrapplingHookContainerCreateEvent.h"
#include "Game/GameEvents/GrapplingHookContainerDetachEvent.h"
#include "Game/GameEvents/GrapplingHookContainerUpdateEvent.h"
#include "Game/GameEvents/GrapplingHookCreateEvent.h"
#include "Game/GameEvents/GrapplingHookUpdateEvent.h"
#include "Game/GameEvents/HandleDropEvent.h"
#include "Game/GameEvents/HandlePickupEvent.h"
#include "Game/GameEvents/InviteEvent.h"
#include "Game/GameEvents/IssueSquadOrderEvent.h"
#include "Game/GameEvents/JoinSquadEvent.h"
#include "Game/GameEvents/KickBanEvent.h"
#include "Game/GameEvents/KilledByEvent.h"
#include "Game/GameEvents/LeaveSquadEvent.h"
#include "Game/GameEvents/MedalEvent.h"
#include "Game/GameEvents/MissileInitEvent.h"
#include "Game/GameEvents/PlayerTearGassedEvent.h"
#include "Game/GameEvents/PythonCommandEvent.h"
#include "Game/GameEvents/RadioMessageEvent.h"
#include "Game/GameEvents/RankEvent.h"
#include "Game/GameEvents/RequestEvent.h"
#include "Game/GameEvents/SetAcceptOrderEvent.h"
#include "Game/GameEvents/SetNightVisionEvent.h"
#include "Game/GameEvents/SetPrivateSquadEvent.h"
#include "Game/GameEvents/SetSquadLeaderEvent.h"
#include "Game/GameEvents/SpottedEvent.h"
#include "Game/GameEvents/StickyProjectileEvent.h"
#include "Game/GameEvents/StringBlockEvent.h"
#include "Game/GameEvents/SupplyDropEvent.h"
#include "Game/GameEvents/TargetDirectionEvent.h"
#include "Game/GameEvents/ToggleFreeCameraEvent.h"
#include "Game/GameEvents/UAVEvent.h"
#include "Game/GameEvents/UnlockEvent.h"
#include "Game/GameEvents/UpdateTriggerEvent.h"
#include "Game/GameEvents/VerifyPlayerTeamEvent.h"
#include "Game/GameEvents/VoipOnOffEvent.h"
#include "Game/GameEvents/VoipPlayerMuteEvent.h"
#include "Game/GameEvents/VoipSessionEvent.h"
#include "Game/GameServer/ClientInfo.h"
#include "Game/GameServer/ServerInfo.h"
#include "Game/IGameLogic.h"
#include "Game/MapInfo.h"
#include "Game/MapList.h"
#include "IO/BitStream.h"
#include "IO/ChecksumContext.h"
#include "IO/File/FileManager.h"
#include "IO/Stream/IStream.h"
#include "Math/Mat4.h"

using namespace dice::hfe;
using std::string;
using std::vector;

// What the game never set reads as 0, on both sides.
void* operator new(size_t n) { return calloc(1, n ? n : 1); }
void* operator new[](size_t n) { return calloc(1, n ? n : 1); }
void* operator new(size_t n, const std::nothrow_t&) noexcept { return calloc(1, n ? n : 1); }
void* operator new[](size_t n, const std::nothrow_t&) noexcept { return calloc(1, n ? n : 1); }
void operator delete(void* p) noexcept { free(p); }
void operator delete[](void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }
void operator delete[](void* p, size_t) noexcept { free(p); }

extern "C" void gcd_compute_response(char* cdkey, char* challenge, char* response, int method);
// The random number of an answer comes from the script.
static unsigned random_number;
static int random_half;
extern "C" int rand() noexcept { return random_half++ % 2 ? int(random_number & 0xFFFF) : int(random_number >> 16); }
extern "C" void srand(unsigned) noexcept { random_half = 0; }

static string text(const char* format, ...)
{
    char buffer[600];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof buffer, format, args);
    va_end(args);
    return buffer;
}
static vector<unsigned char> bytes(const string& s)
{
    vector<unsigned char> b;
    if (s != "-")
        for (size_t i = 0; i + 1 < s.size(); i += 2) b.push_back(static_cast<unsigned char>(std::stoi(s.substr(i, 2), 0, 16)));
    return b;
}
static string hex(const void* data, size_t n, bool dash = true)
{
    string s;
    for (size_t i = 0; i < n; ++i) s += text("%02x", static_cast<const unsigned char*>(data)[i]);
    return s.empty() && dash ? "-" : s;
}
static string letters(const vector<unsigned char>& b) { return string(b.begin(), b.end()); }
static float real(const string& s) { const unsigned n = std::stoul(s); float f; memcpy(&f, &n, 4); return f; }

// Printing as Blood does.

static string show(bool v) { return v ? "true" : "false"; }
static string show(int v) { return text("%d", v); }
static string show(unsigned v) { return text("%u", v); }
static string show(unsigned char v) { return text("%d", v); }
static string show(short v) { return text("%d", v); }
static string show(unsigned short v) { return text("%d", v); }
static string show(float v) { unsigned n; memcpy(&n, &v, 4); return v != v ? "NaN" : v - v != 0 ? (v < 0 ? "-inf" : "inf") : text("f%08x", n); }
static string show(const string& v) { return "s" + hex(v.data(), v.size(), false); }
static string show(const char* v) { return show(string(v)); }
static string show(const Vec3& v) { return "Vec3 { x: " + show(v.x) + ", y: " + show(v.y) + ", z: " + show(v.z) + " }"; }
template <class T> static string many(const T* v, size_t n)
{
    string s = "[";
    for (size_t i = 0; i < n; ++i) s += (i ? ", " : "") + show(v[i]);
    return s + "]";
}
template <class T, size_t N> static string show(const T (&v)[N]) { return many(v, N); }
static string show(const vector<unsigned char>& v) { return many(v.data(), v.size()); }

struct Shown
{
    string s;
    bool any;
    Shown(const char* name) : s(name), any(false) {}
    template <class T> Shown& of(const char* name, const T& v) { return put(name, show(v)); }
    Shown& put(const char* name, const string& v)
    {
        s += string(any ? ", " : " { ") + name + ": " + v;
        any = true;
        return *this;
    }
    operator string() const { return any ? s + " }" : s; }
};
static vector<unsigned char> part(const unsigned char* b, size_t n) { return vector<unsigned char>(b, b + n); }
static Vec3 row(const Mat4& t, int at) { Vec3 v; v.x = t.m[at]; v.y = t.m[at + 1]; v.z = t.m[at + 2]; return v; }

static string show_event(GameEvent* event)
{
#define EVENT(Class) if (Class* e = dynamic_cast<Class*>(event)) return Shown
    EVENT(ChallengeEvent)("Challenge").of("question", part(reinterpret_cast<unsigned char*>(e->m_challengeString), 10)).of("mod_name", string(e->m_modName, e->m_modNameLength));
    EVENT(ChallengeResponseEvent)("ChallengeResponse").of("answer", e->m_response).of("check", e->m_field58).of("version", e->m_netVersion).of("game", e->m_gameId);
    EVENT(ConnectionTypeEvent)("ConnectionType").of("speed", e->m_connectionType);
    EVENT(DataBlockEvent)("DataBlock").of("is_new", e->m_isNewBlock).of("block", e->m_isNewBlock ? e->m_blockEventId : 0u)
        .of("length", e->m_isNewBlock ? e->m_blockLength : 0u).of("data", part(e->m_data, e->m_isNewBlock ? 0 : e->m_size));
    EVENT(CreatePlayerEvent)("CreatePlayer").of("team", e->m_teamId).of("spawn_group", e->m_spawnGroupId).of("remote", e->m_isRemote).of("player", e->m_playerId)
        .of("net", e->m_playerNetId).of("unknown", e->m_word34).of("is_bot", e->m_isAIPlayer).of("name", string(e->m_playerName, strnlen(e->m_playerName, 31)));
    EVENT(CreateObjectEvent)("CreateObject").of("template", e->m_templateId).of("net", e->m_networkableId).of("team", e->m_defaultTeam).of("count", e->m_mode)
        .of("position", e->m_position).of("rotation", e->m_rotation);
    EVENT(DestroyObjectEvent)("DestroyObject").of("net", e->m_netId);
    EVENT(DestroyPlayerEvent)("DestroyPlayer").of("player", e->m_playerId);
    EVENT(EnterVehicleEvent)("EnterVehicle").of("player", e->m_playerId).of("net", e->m_netId).of("as_soldier", e->m_setAsDefaultVehicle);
    EVENT(ExitVehicleEvent)("ExitVehicle").of("player", e->m_playerId).of("at_exit", e->m_field0D);
    EVENT(PostRemoteEvent)("Post").of("category", e->m_eventCategory).of("id", e->m_eventId).of("delay", e->m_field4C).of("data", part(e->m_payload, e->m_payloadBitSize));
    EVENT(ChangePlayerNameEvent)("ChangePlayerName").of("player", e->m_playerId).of("name", string(e->m_name, strnlen(e->m_name, 31)));
    EVENT(HandleDropEvent)("HandleDrop").of("player", e->m_playerId).of("kit", e->m_kitNetId).of("vehicle", e->m_vehicleNetId).of("position", e->m_position);
    EVENT(HandlePickupEvent)("HandlePickup").of("player", e->m_playerId).of("kit", e->m_kitNetId).of("vehicle", e->m_vehicleNetId);
    EVENT(StringBlockEvent)("StringBlock").of("is_new", e->m_newString).of("length", e->m_newString ? unsigned(e->m_stringSize) : 0u)
        .of("data", part(e->m_dataBuffer, e->m_newString ? 0 : e->m_dataSize));
    EVENT(LeaveSquadEvent)("LeaveSquad").of("team", e->m_team).of("player", e->m_playerId).of("squad", e->m_squadId).of("forget_invitation", e->m_clearInvite);
    EVENT(CommanderEvent)("Commander").of("what", e->m_commanderEventId).of("team", e->m_teamId).of("player", e->m_playerId);
    EVENT(RadioMessageEvent)("RadioMessage").of("message", e->m_messageId).of("sender", e->m_senderId).of("team", e->m_team).of("flags", e->m_field0F)
        .of("channel", e->m_channel).of("kind", e->m_type);
    if (KilledByEvent* e = dynamic_cast<KilledByEvent*>(event))
    {
        const KilledByData& d = e->m_data;
        return Shown("KilledBy").of("killer", d.killerPlayerId).of("victim", d.victimPlayerId).of("killer_lives", d.isKillerPlayerAlive).of("weapon", d.field04)
            .of("template", d.someObjTemplateId).of("vehicle", d.vehicleTemplateId).of("bone", d.lastHitBoneIndex).of("direction", d.lastHitDirection);
    }
    EVENT(ChangeSquadNameEvent)("ChangeSquadName").of("squad", e->m_squadId).of("team", e->m_team).of("player", e->m_playerId).of("name", string(e->m_name, e->m_nameLength));
    EVENT(SetPrivateSquadEvent)("SetPrivateSquad").of("squad", e->m_squadId).of("team", e->m_team).of("private", e->m_isPrivate);
    EVENT(IssueSquadOrderEvent)("IssueSquadOrder").of("squad", e->m_squadId).of("team", e->m_teamId).of("order", e->m_orderId).of("target", e->m_targetNetId)
        .of("points", e->m_points).of("from", e->m_orderType).of("accepted", e->m_flag37);
    EVENT(InviteEvent)("Invite").of("team", e->m_team).of("player", e->m_playerId).of("squad", e->m_squadId).of("invited", e->m_invited);
    EVENT(RankEvent)("Rank").of("kind", e->m_rankType).of("rank", int(e->m_newRank)).of("score", e->m_field14).of("player", e->m_playerId);
    EVENT(SetAcceptOrderEvent)("SetAcceptOrder").of("squad", e->m_squadId).of("team", e->m_team).of("accepted", e->m_isAccepted).of("from", e->m_orderType)
        .of("order", e->m_squadOrderType);
    EVENT(SetSquadLeaderEvent)("SetSquadLeader").of("team", e->m_team).of("player", e->m_playerId).of("squad", e->m_squadId);
    // The two events above are kinds of this one.
    EVENT(JoinSquadEvent)("JoinSquad").of("team", e->m_team).of("player", e->m_playerId).of("squad", e->m_squadId);
    EVENT(SpottedEvent)("Spotted").of("spotter", e->m_spotterVehicleNetId).of("target", e->m_targetNetId).of("x", e->m_position.x).of("z", e->m_position.y)
        .of("team", e->m_team).of("vehicle", unsigned(e->m_vehicleType)).of("message", unsigned(e->m_hudEventId));
    EVENT(ArtilleryEvent)("Artillery").of("kind", e->m_artilleryType).of("team", e->m_team).of("x", e->m_target.x).of("z", e->m_target.y)
        .of("gun", e->m_weaponNetId).of("tick", e->m_fireTick);
    EVENT(CreateKitEvent)("CreateKit").of("template", e->m_kitTemplateId).of("net", e->m_networkableId).of("position", e->m_position).of("place", e->m_creationIndex)
        .of("unlock", e->m_chosenUnlockLevel);
    EVENT(StickyProjectileEvent)("StickyProjectile").of("projectile", e->m_projectileNetId).of("target", e->m_targetNetId).of("part", e->m_targetNetIdCount)
        .of("child", e->m_childIndex).of("player", e->m_playerId).of("ahead", row(e->m_transform, 8)).of("right", row(e->m_transform, 0))
        .of("up", row(e->m_transform, 4)).of("position", row(e->m_transform, 12));
    EVENT(AmbientEffectAreaEvent)("AmbientEffectArea").of("area", e->m_areaId).of("team", e->m_team).of("net", e->m_objectNetId).of("position", e->m_position);
    EVENT(VoipOnOffEvent)("VoipOnOff").of("player", e->m_playerId).of("on", e->m_voipEnabled);
    EVENT(CommanderCamEvent)("CommanderCam").of("position", e->m_position);
    EVENT(SupplyDropEvent)("SupplyDrop").of("team", e->m_team).of("x", e->m_position.x).of("z", e->m_position.y);
    EVENT(VoipPlayerMuteEvent)("VoipPlayerMute").of("muted", e->m_muted).of("player", e->m_mutedPlayerId).of("by", e->m_targetPlayerId);
    // The C++ keeps only the second of the two items.
    EVENT(VoteEvent)("Vote").of("item", e->m_voteItem).of("option", e->m_voteOption).of("votes_for", e->m_votesFor)
        .of("votes_against", e->m_votesAgainst).of("needed", e->m_votesNeeded).of("caster", e->m_voteCaster).of("status", e->m_voteStatus)
        .of("kind", e->m_voteType).of("time", e->m_time);
    EVENT(ToggleFreeCameraEvent)("ToggleFreeCamera");
    EVENT(MedalEvent)("Medal").of("medal", e->m_medal).of("player", e->m_field14).of("grade", e->m_field10);
    EVENT(UnlockEvent)("Unlock").of("kind", e->m_unlockType).of("player", e->m_playerId).put("levels", "[" + many(e->m_unlocks[0], 7) + ", " + many(e->m_unlocks[1], 7) + "]");
    EVENT(MissileInitEvent)("MissileInit").of("projectile", e->m_projectileNetId).of("player", e->m_playerId).of("slot", e->m_weaponSlot)
        .of("from_soldier", e->m_useDefaultVehicle);
    EVENT(UAVEvent)("UAV").of("x", e->m_positionX).of("z", e->m_positionZ).of("team", e->m_team).of("scan", e->m_isScan);
    EVENT(ContentCheckEvent)("ContentCheck").of("scripts", e->m_miscHash).of("archives", e->m_archiveHash).of("level", e->m_levelHash);
    EVENT(TargetDirectionEvent)("TargetDirection").of("net", e->m_netId).of("weapon", e->m_weaponIndex).of("from", e->m_field0C).of("ahead", e->m_field18);
    EVENT(EndOfRoundEvent)("EndOfRound").of("round", e->m_roundId).of("winner", e->m_winnerTeamId).of("victory", e->m_victoryType);
    EVENT(PythonCommandEvent)("PythonCommand").of("command", e->m_commandId).of("player", e->m_playerId).of("count", e->m_argCount).of("values", e->m_args);
    EVENT(RequestEvent)("Request").of("squad", e->m_squadId).of("team", e->m_teamId).of("kind", e->m_requestType);
    EVENT(DropVehicleEvent)("DropVehicle").of("x", e->m_positionX).of("z", e->m_positionZ).of("team", e->m_team).of("flag", e->m_field15);
    EVENT(VoipSessionEvent)("VoipSession").of("session", e->m_sessionId);
    EVENT(KickBanEvent)("KickBan").of("player", e->m_playerId).of("ban", e->m_field10).of("unknown", e->m_field14);
    EVENT(BeginRoundEvent)("BeginRound").of("state", e->m_beginRoundState).of("tick", e->m_nextStateChangeAtTick);
    EVENT(CreateSpawnGroupEvent)("CreateSpawnGroup").of("group", e->m_spawnGroupId).of("team", e->m_team).of("active", e->m_active).of("bots_only", e->m_aiOnly)
        .of("has_points", e->m_hasSpawnPoints).of("x", e->m_x).of("z", e->m_z).of("net", e->m_netId);
    EVENT(RemoveSpawnGroupEvent)("RemoveSpawnGroup").of("group", e->m_spawnGroupId).of("net", e->m_netId);
    EVENT(UpdateTriggerEvent)("UpdateTrigger").of("trigger", e->m_field0C).of("net", e->m_netId).of("least", e->m_min).of("most", e->m_max)
        .of("first", e->m_field30).of("second", e->m_field2C);
    EVENT(GrapplingHookContainerCreateEvent)("HookContainerCreate").of("player", e->m_playerId).of("rope", e->m_ropeNetId).of("segment", e->m_field14).of("along", e->m_field18);
    EVENT(GrapplingHookContainerUpdateEvent)("HookContainerUpdate").of("player", e->m_playerId).of("segment", e->m_segmentIndex).of("along", e->m_t).of("speed", e->m_field18);
    EVENT(GrapplingHookContainerDetachEvent)("HookContainerDetach").of("player", e->m_playerId).of("position", e->m_position);
    EVENT(GrapplingHookCreateEvent)("HookCreate").of("rope", e->m_ropeNetId).of("player", e->m_playerId).of("length", e->m_field14).of("position", e->m_fieldA).of("ahead", e->m_fieldB);
    EVENT(GrapplingHookUpdateEvent)("HookUpdate").of("rope", e->m_ropeNetId).of("segment", e->m_segmentIndex).of("now", e->m_start).of("before", e->m_end).of("flag", e->m_flag28);
    EVENT(PlayerTearGassedEvent)("PlayerTearGassed").of("player", e->m_playerId).of("damage", e->m_gasDamage).of("first", e->m_field14).of("second", e->m_field18);
    EVENT(SetNightVisionEvent)("SetNightVision").of("player", e->m_playerId).of("on", e->m_nightVision);
    EVENT(VerifyPlayerTeamEvent)("VerifyPlayerTeam").of("player_team", e->m_playerTeamId).of("local_team", e->m_localPlayerTeamId).of("player", e->m_playerId).of("local", e->m_localPlayerId);
    EVENT(FixPlayerTeamEvent)("FixPlayerTeam").of("player_team", e->m_playerTeamId).of("local_team", e->m_localPlayerTeamId).of("player", e->m_playerId).of("local", e->m_localPlayerId);
#undef EVENT
    abort();
}

/// An event and what is left of the message; then the message that is written from it.
// There are no areas here.
world::AmbientEffectArea* world::AmbientEffectAreaManager::getAreaFromId(int) { return 0; }

// Bytes that name something outside its range end the game with an assertion
// while they are read or written. Blood refuses them, so here the stop is caught
// and `f` answers no.
static sigjmp_buf stopped;
static volatile bool stoppable = false;

template <class F>
static bool goes_on(F f)
{
    if (sigsetjmp(stopped, 1)) { stoppable = false; return false; }
    stoppable = true;
    const bool ok = f();
    stoppable = false;
    return ok;
}

static void event(vector<string>& out, const vector<string>& v)
{
    static GameEventManager* const manager = new GameEventManager(false);
    vector<unsigned char> b = bytes(v[1]);
    b.resize(b.size() + 8);
    Vec3 origin;
    origin.x = real(v[2]);
    origin.y = real(v[3]);
    origin.z = real(v[4]);
    io::BitStream s(b.data(), b.size() - 8);
    s.setBitSize((b.size() - 8) * 8);
    s.setReadMode();
    s.setCompressionVector(origin);
    GameEvent* volatile e = nullptr;
    if (!goes_on([&] { e = manager->readGameEvent(&s); return e != nullptr; })) { out.push_back("refused"); return; }
    out.push_back(show_event(e) + text(" at %u", s.getBitPosition()));
    io::BitStream back(400u);
    memset(back.m_buffer, 0, 400);
    back.setCompressionVector(origin);
    if (goes_on([&] { return manager->writeGameEvent(&back, SmartPtr<GameEvent>(e)); }))
        out.push_back(text("again %u ", back.m_highWaterBits) + hex(back.m_buffer, (back.m_highWaterBits + 7) / 8));
    else out.push_back("not written");
    e->release();
}

// One end of a connection, and the packets it made.
struct Packet { vector<unsigned char> bytes; bool any; };
struct End
{
    GameEventManager* queue;
    DataBlockManager* blocks;
    StringManager* chats;
    vector<Packet> packets;
    End() : queue(new GameEventManager(false)), blocks(new DataBlockManager(queue, false)), chats(new StringManager(queue)) { queue->setStreamManagerId(0); }
};

// What the managers tell the game about is printed.
static vector<string>* told;
struct Posts : EventManager
{
    unsigned int postEvent(EventCategory, EventNode* node, float) override
    {
        if (DataBlockReadyEvent* e = dynamic_cast<DataBlockReadyEvent*>(node)) told->push_back(text("block %u ", e->m_blockEventId) + hex(e->m_data, e->m_size));
        else if (StringReceivedEvent* e = dynamic_cast<StringReceivedEvent*>(node))
            told->push_back(text("chat %d %d %d %d %d ", e->m_channel, e->m_type, e->m_senderId, e->m_targetId, e->m_flags) + hex(e->m_message, e->m_messageLength));
        // Only a server is told that its last word before a restart arrived.
        else if (dynamic_cast<RemoteEvent*>(node) == nullptr) abort();
        return 0;
    }
};

static void step(vector<string>& out, End& e, End& other, const vector<string>& v)
{
    if (v[0] == "push")
    {
        vector<unsigned char> b = bytes(v[2]);
        io::BitStream s(b.data(), b.size());
        s.setBitSize(b.size() * 8);
        s.setReadMode();
        GameEvent* volatile event = nullptr;
        if (goes_on([&] { event = e.queue->readGameEvent(&s); return event != nullptr; }))
        {
            event->addRef();
            e.queue->addEvent(event);
        }
    }
    else if (v[0] == "block") { const vector<unsigned char> b = bytes(v[3]); e.blocks->enqueueDataBlock(std::stoul(v[2]), b.data(), b.size()); }
    else if (v[0] == "chat")
        e.chats->enqueueString(TargetChannel(std::stoi(v[2])), ChannelMessageType(std::stoi(v[3])), std::stoi(v[4]), letters(bytes(v[7])), std::stoi(v[5]), std::stoi(v[6]));
    else if (v[0] == "update") { e.blocks->update(); e.chats->update(); }
    else if (v[0] == "pack")
    {
        const unsigned size = std::stoul(v[2]);
        io::BitStream s(size);
        memset(s.m_buffer, 0, size);
        unsigned one = 1;
        for (int i = std::stoi(v[3]); i > 0; --i) s.writeBits(&one, 1);
        PacketStatus status;
        memset(&status, 0, sizeof status);
        e.queue->m_error = 0;
        e.queue->transmit(&s, status, 0);
        const unsigned count = (s.m_highWaterBits + 7) / 8;
        const bool any = status.m_streamManagerMask & 1;
        out.push_back(text("packed %d %d %u ", e.queue->m_error == 0, any, s.m_highWaterBits) + hex(s.m_buffer, count));
        e.packets.push_back(Packet{vector<unsigned char>(s.m_buffer, s.m_buffer + count), any});
    }
    else if (v[0] == "tell")
    {
        PacketStatus status;
        memset(&status, 0, sizeof status);
        bool arrived = v[3] == "1";
        if (e.packets[std::stoul(v[2])].any) e.queue->handlePacketStatus(status, arrived);
    }
    else if (v[0] == "get")
    {
        vector<unsigned char> b = e.packets[std::stoul(v[2])].bytes;
        io::BitStream s(b.data(), b.size());
        s.setBitSize(b.size() * 8);
        s.setReadMode();
        s.skipBits(std::stoi(v[3]));
        const bool good = other.queue->processReceivedPacket(&s);
        out.push_back(text("read %d at %u", good, s.getBitPosition()));
        while (GameEvent* const event = other.queue->getNextRcvdEvent())
        {
            out.push_back("got " + show_event(event));
            if (DataBlockEvent* d = dynamic_cast<DataBlockEvent*>(event))
                d->m_isNewBlock ? other.blocks->newDataBlock(d->m_blockEventId, d->m_blockLength) : other.blocks->addDataChunk(d->m_data, d->m_size);
            if (StringBlockEvent* d = dynamic_cast<StringBlockEvent*>(event))
                d->m_newString ? other.chats->newStringDataBlock(d->m_stringSize) : other.chats->addStringDataChunk(d->m_dataBuffer, d->m_dataSize, true);
            event->release();
        }
    }
    else abort();
}

// The files of the sums. A stand-in is a table of functions that do nothing but for the slots set below.
static int64_t nothing() { return 0; }
struct Table
{
    void* slots[300];
    Table() { for (void*& s : slots) s = reinterpret_cast<void*>(&nothing); }
    template <class M, class F> Table& on(M method, F* function)
    {
        ptrdiff_t raw[2];
        static_assert(sizeof method == sizeof raw, "a pointer to a virtual method is two words");
        memcpy(raw, &method, sizeof raw);
        const ptrdiff_t slot = (raw[0] - 1) / 8;
        if (slot < 0 || slot >= 300) abort();  // not a virtual method
        slots[slot] = reinterpret_cast<void*>(function);
        return *this;
    }
};
struct File { void** table; string name; FILE* file; long size; };
static string scripts;
static vector<io::IArchive*> archives;
static void sums(vector<string>& out, const vector<string>& v)
{
    typedef io::INonlinearStream Stream;
    static Table files, archive, stream, clock;
    files.on(&io::FileManager::getAllArchives, +[](void*, vector<io::IArchive*>& all) { all = archives; })
        .on(&io::FileManager::open, +[](void*, const string& name, int, int, int) -> File* {
            string path = scripts + "/" + name;
            // An archive is asked for in small letters, and found, because the game's file system does not tell them apart.
            for (io::IArchive* a : archives)
            {
                const string& real = reinterpret_cast<File*>(a)->name;
                if (real.size() == name.size() && strcasecmp(real.c_str(), name.c_str()) == 0) path = real;
            }
            FILE* const file = fopen(path.c_str(), "rb");
            if (!file) return 0;
            fseek(file, 0, SEEK_END);
            File* const f = new File{stream.slots, name, file, ftell(file)};
            rewind(file);
            return f;
        });
    archive.on(&io::IArchive::getFilename, +[](File* f) -> const string* { return &f->name; });
    stream.on(&Stream::getAvailableBytes, +[](File* f) { return int(f->size - ftell(f->file)); })
        .on(&Stream::read, +[](File* f, void* to, unsigned n) { return unsigned(fread(to, 1, n, f->file)); })
        .on(&Stream::getSize, +[](File* f) { return int(f->size); })
        .on(&Stream::seek, +[](File* f, int, int at) { return fseek(f->file, at, SEEK_SET); })
        .on(&Stream::release, +[](File* f) { return fclose(f->file); });
    clock.on(&System::getWallClockTime, +[](void*) { return 0.0; });
    static File here = {files.slots}, now = {clock.slots};
    io::fileManager = reinterpret_cast<io::FileManager*>(&here);
    g_system = reinterpret_cast<System*>(&now);
    scripts = v[2];
    archives.clear();
    for (size_t i = 3; i < v.size(); ++i) archives.push_back(reinterpret_cast<io::IArchive*>(new File{archive.slots, v[i]}));
    io::ChecksumContext context;
    context.setChallengeOrdinal(std::stoi(v[1]));
    context.runMiscChecksum();
    context.runArchiveChecksum();
    out.push_back(hex(context.getMiscHash(), 16) + " " + hex(context.getArchiveHash(), 16) + " " + hex(context.getLevelHash(), 16));
}

static string server(const vector<unsigned char>& b)
{
    // It is told how to reach the voice server.
    static Table logic;
    static File here = {logic.slots};
    gameLogic = reinterpret_cast<IGameLogic*>(&here);
    ServerInfo info;
    info.updateFromDataBlock(b.data(), b.size());
    const ServerInfoBlock& i = info.m_block;
#define YES(name, field) .of(name, i.field == 1)
    return Shown("ServerInfo").of("name", i.gameName).put("welcome", many(i.welcomeMessages.data(), i.welcomeMessages.size()))
        YES("asks", requestResponse) YES("voice", voipEnabled) YES("nose_camera", allowNoseCam) YES("hit_indicator", hitIndicator)
        YES("punish_team_kills", tkPunishDefault) YES("free_camera", allowFreeCam) YES("outside_views", allowExternalViews)
        .of("voice_address", i.voipServerAddress).of("voice_port", i.voipServerPort).of("voice_client_port", i.voipBFClientPort)
        .of("voice_quality", i.voipQuality).of("query_port", i.gameSpyPort).of("radio_interval", i.radioSpamInterval).of("radio_most", i.radioMaxSpamFlagCount)
        .of("radio_blocked", i.radioBlockedDuration) YES("checks_content", useContentChecking) YES("votes", votingEnabled)
        .of("players_to_start", i.numPlayersNeededToStart) YES("mines_hurt_friends", friendlyFireWithMines) YES("votes_by_team", teamVoteOnly)
        YES("no_vehicles", noVehicles) YES("always_true", alwaysTrue).of("rounds", i.roundsPerMap).of("spawn_time", i.spawnTime).of("time_limit", i.timeLimit)
        .of("ticket_ratio", i.ticketRatio).of("team_ratio", i.teamRatioPercent) YES("balances_teams", autoBalanceTeam) YES("global_unlocks", useGlobalUnlocks)
        .of("bot_ratio", i.coopBotRatio).of("bot_count", i.coopBotCount).of("bot_difficulty", i.coopBotDifficulty);
#undef YES
}
static string map_info(const vector<unsigned char>& b)
{
    MapInfo i;
    i.setFromDataBlock(b.data(), b.size());
    const bool last[2] = {i.m_field18, i.m_field19};
    return Shown("MapInfo").of("game_mode", i.m_gameMode).of("level_path", i.m_levelPath).of("name", i.m_mapName).of("players", i.m_maxNumberOfPlayers)
        .of("commander", i.m_commanderEnabled).of("check_from", i.m_challengeOrdinal).of("unknown", last);
}
static string maps(const vector<unsigned char>& b)
{
    MapList list;
    list.updateFromDataBlock(b.data(), b.size());
    string s = "[";
    for (const MapList::Entry& e : list.m_entries) s += (s.size() > 1 ? ", " : "") + string(Shown("ListedMap").of("name", e.name).of("game_mode", e.gameMode).of("size", e.mapSize));
    return Shown("MapList").of("now", list.m_currentMap).put("maps", s + "]");
}
static string client(const vector<string>& v)
{
    ClientInfo i;
    i.setPlayerName(letters(bytes(v[1])));
    i.setClanTag(letters(bytes(v[2])));
    i.m_playerNameHash = std::stoul(v[3]);
    i.m_profileId = std::stoi(v[4]);
    i.setGameSpyAuth(letters(bytes(v[5])));
    i.m_usesVoip = v[6] == "1";
    i.updateNetBuffer();
    return hex(i.getNetBuffer(), i.getNetBufferSize());
}

template <class T> static void known(unsigned id) { static GameEventMakerMaker<T> maker; gameEventRegistry->registerEventMaker(id, std::to_string(id), &maker); }
static void know_all()
{
    // The numbers of Game::registerGameEvents.
    known<ChallengeEvent>(1); known<ChallengeResponseEvent>(2); known<ConnectionTypeEvent>(3); known<DataBlockEvent>(4); known<CreatePlayerEvent>(5);
    known<CreateObjectEvent>(6); known<DestroyObjectEvent>(7); known<DestroyPlayerEvent>(8); known<EnterVehicleEvent>(9); known<ExitVehicleEvent>(10);
    known<PostRemoteEvent>(11); known<ChangePlayerNameEvent>(12); known<HandleDropEvent>(13); known<HandlePickupEvent>(14); known<StringBlockEvent>(15);
    known<JoinSquadEvent>(16); known<LeaveSquadEvent>(17); known<CommanderEvent>(19); known<RadioMessageEvent>(20); known<KilledByEvent>(21);
    known<ChangeSquadNameEvent>(22); known<SetPrivateSquadEvent>(23); known<IssueSquadOrderEvent>(24); known<InviteEvent>(25); known<RankEvent>(26);
    known<SetAcceptOrderEvent>(27); known<SetSquadLeaderEvent>(28); known<SpottedEvent>(29); known<ArtilleryEvent>(30); known<CreateKitEvent>(31);
    known<StickyProjectileEvent>(32); known<AmbientEffectAreaEvent>(34); known<VoipOnOffEvent>(35); known<CommanderCamEvent>(36); known<SupplyDropEvent>(37);
    known<VoipPlayerMuteEvent>(38); known<VoteEvent>(39); known<ToggleFreeCameraEvent>(40); known<MedalEvent>(41); known<UnlockEvent>(42);
    known<MissileInitEvent>(43); known<UAVEvent>(45); known<ContentCheckEvent>(46); known<TargetDirectionEvent>(47); known<EndOfRoundEvent>(48);
    known<PythonCommandEvent>(49); known<RequestEvent>(50); known<DropVehicleEvent>(51); known<VoipSessionEvent>(54); known<KickBanEvent>(55);
    known<BeginRoundEvent>(56); known<CreateSpawnGroupEvent>(57); known<RemoveSpawnGroupEvent>(58); known<UpdateTriggerEvent>(59);
    known<GrapplingHookContainerCreateEvent>(60); known<GrapplingHookContainerUpdateEvent>(61); known<GrapplingHookContainerDetachEvent>(62);
    known<GrapplingHookCreateEvent>(63); known<GrapplingHookUpdateEvent>(64); known<PlayerTearGassedEvent>(65); known<SetNightVisionEvent>(66);
    known<VerifyPlayerTeamEvent>(68); known<FixPlayerTeamEvent>(69);
}

// Where the game's own code stopped, if it did.
static string line;
static void say_where(int signal)
{
    if (signal == SIGABRT && stoppable) siglongjmp(stopped, 1);
    fprintf(stderr, "signal %d at: %s\n", signal, line.c_str());
    _exit(1);
}

static void say_what(DebugType, const string&, const string& file, int at, const string&, const string& words, const string&, void*)
{
    if (!stoppable) fprintf(stderr, "%s %d: %s\n", file.c_str(), at, words.c_str());
}

int main(int, char** args)
{
    for (int type = 0; type < DebugTypeCount; ++type) setDebugCallback(DebugType(type), say_what, nullptr);
    signal(SIGABRT, say_where);
    signal(SIGSEGV, say_where);
    std::ifstream script(args[1]);
    vector<string> out;
    told = &out;
    eventManager = new Posts;
    // A server marks an object as known to a client once the event that makes it arrived. A client has nobody to mark it for.
    static Table running;
    static void** const slots = running.slots;
    game = reinterpret_cast<decltype(game)>(const_cast<void***>(&slots));
    // An area is looked up while its event is read.
    world::ambientEffectAreaManager = reinterpret_cast<world::AmbientEffectAreaManager*>(const_cast<void***>(&slots));
    know_all();
    End* a = new End;
    End* b = new End;
    while (std::getline(script, line))
    {
        if (line.empty()) continue;
        out.push_back("> " + line);
        std::istringstream words(line);
        vector<string> v;
        for (string w; words >> w;) v.push_back(w);
        if (v[0] == "event") event(out, v);
        else if (v[0] == "ends") { a = new End; b = new End; }
        else if (v[0] == "server") out.push_back(server(bytes(v[1])));
        else if (v[0] == "map") out.push_back(map_info(bytes(v[1])));
        else if (v[0] == "maps") out.push_back(maps(bytes(v[1])));
        else if (v[0] == "client") out.push_back(client(v));
        else if (v[0] == "turned")
        {
            Mat4 m = Mat4::getIdentity();
            setRotationZXY(m, real(v[1]), real(v[2]), real(v[3]));
            string s;
            for (const float f : m.m) { unsigned n; memcpy(&n, &f, 4); s += (s.empty() ? "" : " ") + text("%u", n); }
            out.push_back(s);
        }
        else if (v[0] == "answer")
        {
            random_number = std::stoul(v[3]);
            char answer[73];
            string question = letters(bytes(v[2]));
            gcd_compute_response(&v[1][0], &question[0], answer, 0);
            out.push_back(hex(answer, 73));
        }
        else if (v[0] == "sums") sums(out, v);
        else if (v[1] == "a") step(out, *a, *b, v);
        else step(out, *b, *a, v);
        if (out.size() > 4000) { for (const string& s : out) puts(s.c_str()); out.clear(); }
    }
    for (const string& s : out) puts(s.c_str());
    fflush(stdout);
    _exit(0);
}
