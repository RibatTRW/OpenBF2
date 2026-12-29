// [CHOSEN, not recovered] Writes down what the C++ client receives, sends, holds and draws, so that
// another client can be compared with it tick by tick. README.md is the layout.

#include "Format.h"
#include "Hooks.h"

#include "../BF2/Core/System.h"
#include "../BF2/Game/Common/PlayerAction.h"
#include "../BF2/Game/GameLogic/ScoreSystem/ScoreManager.h"
#include "../BF2/Game/GameLogic/ScoreSystem/TeamScore.h"
#include "../BF2/Game/GameLogic/SquadManager/ISquadInfo.h"
#include "../BF2/Game/GameLogic/SquadManager/ISquadManager.h"
#include "../BF2/Game/HudInformationLayer.h"
#include "../BF2/Game/IGame.h"
#include "../BF2/Game/IGameLogic.h"
#include "../BF2/Game/Main/BF2ClientSeams.h"
#include "../BF2/Game/Objects/GameLogicComp/IArmorGLComp.h"
#include "../BF2/Game/Objects/IControlPoint.h"
#include "../BF2/Game/Objects/IObject.h"
#include "../BF2/Game/Objects/IPlayer.h"
#include "../BF2/Game/Objects/ISoldier.h"
#include "../BF2/Game/Objects/IWeaponObject.h"
#include "../BF2/Game/Objects/ObjectLayoutAccess.h"
#include "../BF2/Game/Objects/ObjectTemplate.h"
#include "../BF2/Game/Objects/Projectiles/GenericProjectile.h"
#include "../BF2/IO/Network/INetworkable.h"
#include "../BF2/Math/Mat4.h"
#include "../BF2/Physics/IPhysicsNode.h"
#include "../BF2/RendMisc/IRenderView.h"
#include "../BF2/RendMisc/IRenderer.h"
#include "../BF2/Scene/Object/ObjectManager.h"
#include "../BF2/Scene/Object/ObjectTypes/Game/IPlayerControlObject.h"
#include "../BF2/Scene/Object/ObjectUtil.h"
#include "../BF2/Scene/Object/PlayerManager.h"
#include "../BF2/Scene/Object/PlayerScoreData.h"

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace dice {
namespace hfe {
extern IBase* squadManager;
namespace world { extern IBase* scoreManager; }
} // namespace hfe
} // namespace dice

namespace clientrecord {

using namespace dice::hfe;

/// Reads the display's variables, which HudInformationLayer keeps private.
class HudValues
{
public:
    template <class Visit>
    static void each(HudInformationLayer& hud, Visit visit)
    {
        for (std::map<std::string, int>::const_iterator it = hud.m_names.begin(); it != hud.m_names.end(); ++it)
        {
            Bytes value;
            if (write(value, hud, it->second))
                visit(it->first, value);
        }
    }

private:
    static bool write(Bytes& out, HudInformationLayer& hud, int id)
    {
        // A bool is read as a byte: a variable nobody has set yet need not hold a valid one.
        if (const bool* const v = find(hud.m_bools.values, id))
            out = displayNumber(kBool, *reinterpret_cast<const unsigned char*>(v));
        else if (const int* const v = find(hud.m_ints.values, id))
            out = displayNumber(kInt, static_cast<std::uint32_t>(*v));
        else if (const float* const v = find(hud.m_floats.values, id))
        {
            std::uint32_t bits;
            std::memcpy(&bits, v, sizeof bits);
            out = displayNumber(kFloat, bits);
        }
        else if (const char* const* const v = find(hud.m_strings.values, id))
            out = displayText(*v);
        else if (const wchar_t* const* const v = find(hud.m_wideStrings.values, id))
            out = displayText(*v);
        else
            return false;
        return true;
    }
    template <class T>
    static T* find(const std::map<int, T*>& values, int id)
    {
        const typename std::map<int, T*>::const_iterator it = values.find(id);
        return it == values.end() ? nullptr : it->second;
    }
};

namespace {

// ObjectCache keeps soldiers, vehicles and grenades built ahead of use in the world, at its origin.
const unsigned int kInObjectCache = 0x20;
// One frame in fifteen seconds also gets the list of what was drawn: 40 in ten minutes.
const unsigned int kTicksPerDrawnFrame = 450;

struct Recorder
{
    std::FILE* file = nullptr;
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
    Names names;
    Changes objects, weapons, players, squads, display;
    Events received, actions, sent, effects, sounds, frames;
    unsigned int nextDrawnTick = 0;
    bool listDrawn = false;
    Events drawn;
};

Recorder* g_recorder = nullptr;

void close(Recorder& r, bool whole)
{
    const Bytes end = endMark();
    whole = whole && std::fwrite(end.bytes().data(), 1, end.size(), r.file) == end.size();
    if (std::fclose(r.file) != 0 || !whole)
        std::fprintf(stderr, "[client record] the file is not whole: %s\n", std::strerror(errno));
    r.file = nullptr;
}

Recorder* openRecorder()
{
    const char* const path = std::getenv("BF2_CLIENT_RECORD");
    if (!path || !*path)
        return nullptr;
    std::FILE* const file = std::fopen(path, "wb");
    if (!file)
    {
        std::fprintf(stderr, "[client record] cannot write %s: %s; nothing is recorded\n", path, std::strerror(errno));
        return nullptr;
    }
    // Never freed: the client's parts still call the recorder while the program ends.
    g_recorder = new Recorder;
    g_recorder->file = file;
    const Bytes start = header();
    std::fwrite(start.bytes().data(), 1, start.size(), file);
    std::fprintf(stderr, "[client record] writing to %s\n", path);
    std::atexit([] {
        if (g_recorder->file)
            close(*g_recorder, true);
    });
    return g_recorder;
}

Recorder* recorder()
{
    static Recorder* const instance = openRecorder();
    return instance && instance->file ? instance : nullptr;
}

template <class T>
T* as(const IBase* object, unsigned int iid)
{
    return object ? static_cast<T*>(const_cast<IBase*>(object)->queryInterface(iid)) : nullptr;
}

std::uint32_t idOf(const world::IObject* object)
{
    return object ? object->getObjectId() : kNobody;
}

std::uint16_t networkId(const world::IObject* object)
{
    const io::INetworkable* const networkable = object ? object->getNetworkable() : nullptr;
    return networkable ? static_cast<std::uint16_t>(networkable->m_networkableId) : kNone;
}

void copy(float (&to)[3], const Vec3& from)
{
    to[0] = from.x;
    to[1] = from.y;
    to[2] = from.z;
}

/// The three axes and the place: twelve floats, without the matrix's constant column.
void copy(float (&to)[12], const Mat4& from)
{
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 3; ++column)
            to[row * 3 + column] = from.m[row * 4 + column];
}

bool kindOf(world::IObject* object, Kind& kind)
{
    const unsigned int classId = object->getTemplate()->getClassID();
    if (classId == world::CID_FreeCameraTemplate)
        return false;
    if (classId == world::CID_SoldierTemplate)
        kind = kSoldier;
    else if (object->queryInterface(world::IID_IProjectileObject))
        kind = kProjectile;
    else if (object->queryInterface(world::IID_IPlayerControlObject))
        kind = object->getParent() ? kPart : kVehicle;
    else if (object->getNetworkable())
        kind = kOther;
    else
        return false;
    return true;
}

ObjectRow objectRow(Names& names, Kind kind, world::IObject* object)
{
    ObjectRow row = {};
    row.kind = kind;
    row.network = networkId(object);
    row.name = names.of(object->getTemplate()->getName());
    row.parent = idOf(object->getParent());
    row.flags = object->getFlags();
    copy(row.place, object->getAbsoluteTransformation());
    if (const world::IPhysicsNode* const physics =
            static_cast<world::IPhysicsNode*>(world::object_detail::LayoutAccess::physicsNode(object)))
    {
        copy(row.speed, physics->getPositionalSpeed());
        copy(row.turning, physics->getRotationalSpeed());
    }
    if (world::IArmorGLComp* const armor = static_cast<world::IArmorGLComp*>(object->getArmorComponent()))
        row.hitPoints = armor->getHitPoints();
    if (kind == kSoldier)
        row.state = static_cast<std::uint8_t>(as<world::ISoldier>(object, world::IID_ISoldier)->getPose());
    else if (kind == kVehicle || kind == kPart)
        row.state = static_cast<std::uint8_t>(
            as<world::IPlayerControlObject>(object, world::IID_IPlayerControlObject)->getTeam());
    return row;
}

WeaponRow weaponRow(Names& names, world::IObject* object, world::IWeaponObject* weapon)
{
    WeaponRow row = {};
    row.network = networkId(object);
    row.name = names.of(object->getTemplate()->getName());
    row.parent = idOf(object->getParent());
    row.rounds = static_cast<std::uint32_t>(weapon->getAmmoInMag(0));
    row.magazines = static_cast<std::uint32_t>(weapon->getCurrentNrOfMags());
    row.flags = (weapon->isFiring() ? kWeaponFiring : 0) | (weapon->isReloading() ? kWeaponReloading : 0);
    row.fireAtTick = static_cast<std::uint32_t>(weapon->getFireAtTick());
    row.heat = weapon->getHeat();
    row.deviation = weapon->getDeviation();
    row.zoom = static_cast<std::uint32_t>(weapon->getZoom());
    return row;
}

void seeObjects(Recorder& r)
{
    const std::map<unsigned int, world::IObject*>& all = world::objectManager->getAllRegisteredObjects();
    for (std::map<unsigned int, world::IObject*>::const_iterator it = all.begin(); it != all.end(); ++it)
    {
        world::IObject* const object = it->second;
        if (!object || !object->getTemplate() || object->isObjectDestroyed() || object->getFlags() & kInObjectCache)
            continue;
        Kind kind;
        if (world::IWeaponObject* const weapon = as<world::IWeaponObject>(object, world::IID_IWeaponObject))
            r.weapons.see(it->first, weaponRow(r.names, object, weapon).bytes());
        else if (kindOf(object, kind))
            r.objects.see(it->first, objectRow(r.names, kind, object).bytes());
    }
}

OwnRow ownRow()
{
    world::IPlayer* const player = world::playerManager->getLocalHumanPlayer();
    world::IObject* const body = player->getDefaultVehicle();
    world::IObject* const vehicle = player->getVehicle();
    const world::ISoldier* const soldier = as<world::ISoldier>(body, world::IID_ISoldier);
    const world::IPlayerControlObject* const control =
        as<world::IPlayerControlObject>(vehicle, world::IID_IPlayerControlObject);
    OwnRow row = {};
    row.player = static_cast<std::uint32_t>(player->getId());
    row.soldier = idOf(body);
    row.vehicle = idOf(vehicle);
    row.seat = control ? static_cast<std::uint32_t>(control->getPcoId()) : 0;
    for (int slot = 0; slot < 3; ++slot)
        row.weapons[slot] = idOf(control ? control->getActiveWeapon(slot) : nullptr);
    if (soldier)
    {
        row.item = static_cast<std::uint32_t>(const_cast<world::ISoldier*>(soldier)->getActiveItemIndex());
        row.stamina = soldier->getCurrentAbility();
    }
    row.firstPerson = player->hasFirstPersonView();
    row.openingAngle = player->getFov();
    return row;
}

void seePlayers(Recorder& r)
{
    const world::IPlayer* const local = world::playerManager->getLocalHumanPlayer();
    const std::list<world::IPlayer*>& players = world::playerManager->getPlayers();
    for (std::list<world::IPlayer*>::const_iterator it = players.begin(); it != players.end(); ++it)
    {
        world::IPlayer* const p = *it;
        if (!p)
            continue;
        PlayerRow row = {};
        row.name = r.names.of(p->getName());
        row.team = static_cast<std::uint8_t>(p->getTeam());
        row.squad = static_cast<std::uint8_t>(p->getSquadId());
        row.flags = (p->getIsAIPlayer() ? kBot : 0) | (p->getIsAlive() ? kAlive : 0) |
            (p->getIsManDown() ? kManDown : 0) | (p->getIsCommander() ? kCommander : 0) |
            (p->getIsSquadLeader() ? kSquadLeader : 0) | (p->getIsConnected() ? kConnected : 0) |
            (p == local ? kLocal : 0);
        row.kit = static_cast<std::uint32_t>(p->getKit());
        row.spawnGroup = static_cast<std::uint32_t>(p->getSpawnGroup());
        row.spawnAtTick = p->getSpawnAtTick();
        row.ping = p->getPing();
        row.soldier = idOf(p->getDefaultVehicle());
        row.vehicle = idOf(p->getVehicle());
        if (const world::PlayerScoreData* const score = p->getScoreData())
        {
            const int counts[6] = { score->m_field04, score->m_field08, score->m_field0C, score->m_field10,
                score->m_field14, score->m_field18 };
            row.score = static_cast<std::uint32_t>(score->m_score);
            for (int i = 0; i < 6; ++i)
                row.counts[i] = static_cast<std::uint32_t>(counts[i]);
            row.rank = static_cast<std::uint32_t>(score->m_rank);
        }
        r.players.see(static_cast<std::uint32_t>(p->getId()), row.bytes());
    }
}

void seeSquads(Recorder& r)
{
    ISquadManager* const squads = static_cast<ISquadManager*>(squadManager);
    for (int team = 1; squads && team <= 2; ++team)
        for (int number = 1; number <= 9; ++number)
            if (ISquadInfo* const squad = squads->getSquadInfo(team, number))
            {
                const SquadRow row = { squad->getSquadName(), squad->getIsPrivate(),
                    static_cast<std::uint32_t>(squads->getSquadLeader(team, number)),
                    static_cast<std::uint32_t>(squad->getSpawnGroupId()) };
                r.squads.see(static_cast<std::uint32_t>(team * 100 + number), row.bytes());
            }
}

RoundRow roundRow()
{
    RoundRow row = {};
    row.status = static_cast<std::uint8_t>(gameLogic->getGameStatus());
    row.begin = static_cast<std::uint8_t>(gameLogic->getBeginRoundState());
    row.nextChange = gameLogic->getTimeToNextStateChange();
    if (world::IScoreManager* const scores = static_cast<world::IScoreManager*>(world::scoreManager))
    {
        row.winner = static_cast<std::uint8_t>(scores->getWinner());
        row.victory = static_cast<std::uint8_t>(scores->getVictoryType());
        for (unsigned int team = 1; team <= 2; ++team)
            row.tickets[team - 1] = static_cast<std::uint32_t>(scores->getTeamScore(team)->m_tickets);
    }
    const std::map<unsigned int, world::IObject*>& points = *gameLogic->getControlPointMap();
    for (std::map<unsigned int, world::IObject*>::const_iterator it = points.begin(); it != points.end(); ++it)
    {
        FlagRow flag = {};
        flag.id = it->first;
        if (world::IControlPoint* const point = as<world::IControlPoint>(it->second, world::IID_IControlPoint))
        {
            flag.team = static_cast<std::uint8_t>(point->getTeam());
            flag.state = static_cast<std::uint8_t>(point->getCapturingState());
            flag.counter = point->getTakeOverCounter();
        }
        row.flags.push_back(flag);
    }
    return row;
}

void seeDisplay(Recorder& r)
{
    if (g_hudInformationLayer)
        HudValues::each(*static_cast<HudInformationLayer*>(g_hudInformationLayer),
            [&r](const std::string& name, const Bytes& value) { r.display.see(r.names.of(name), value); });
}

void writeTick(Recorder& r, int steps)
{
    // While a level loads or ends there is no world to read, but packets and actions still pass.
    const bool world = game && gameLogic && world::playerManager && world::objectManager &&
        gameLogic->getControlPointMap() && world::playerManager->getLocalHumanPlayer();
    if (world)
    {
        seeObjects(r);
        seePlayers(r);
        seeSquads(r);
        seeDisplay(r);
    }
    Bytes groups[kGroups];
    groups[kReceived] = r.received.take();
    groups[kActions] = r.actions.take();
    groups[kSent] = r.sent.take();
    groups[kObjects] = r.objects.take();
    groups[kOwn] = world ? ownRow().bytes() : Bytes();
    groups[kWeapons] = r.weapons.take();
    groups[kPlayers] = r.players.take();
    groups[kSquads] = r.squads.take();
    groups[kRound] = world ? roundRow().bytes() : Bytes();
    groups[kEffects] = r.effects.take();
    groups[kSounds] = r.sounds.take();
    groups[kDisplay] = r.display.take();
    groups[kFrames] = r.frames.take();
    groups[kNames] = r.names.takeNew();

    const Bytes tick = tickBytes(
        static_cast<std::uint32_t>(WorldPref::getTickCount()), static_cast<std::uint32_t>(steps), groups);
    if (std::fwrite(tick.bytes().data(), 1, tick.size(), r.file) != tick.size())
        close(r, false);
}

Bytes payload(const unsigned char* bytes, unsigned int bits)
{
    Bytes out;
    out.block(bytes, (bits + 7) / 8);
    return out;
}

} // namespace
} // namespace clientrecord

using namespace clientrecord;

extern "C" {

void bf2ClientRecordReceived(const unsigned char* bytes, unsigned int bits)
{
    if (Recorder* const r = recorder())
        r->received.add(payload(bytes, bits));
}

void bf2ClientRecordSent(const unsigned char* bytes, unsigned int bits)
{
    if (Recorder* const r = recorder())
        r->sent.add(payload(bytes, bits));
}

void bf2ClientRecordAction(const void* queued)
{
    Recorder* const r = recorder();
    if (!r)
        return;
    const PlayerAction& action = *static_cast<const PlayerAction*>(queued);
    ActionRow row = {};
    row.index = static_cast<std::uint32_t>(action.m_inputIndex);
    for (int i = 0; i < 6; ++i)
        row.axis[i] = action.m_axis[i];
    row.buttonsLow = action.m_buttonMaskLow;
    row.buttonsHigh = action.m_buttonMaskHigh;
    row.flag = action.m_flag;
    r->actions.add(row.bytes());
}

void bf2ClientRecordStep(int ticks)
{
    Recorder* const r = recorder();
    if (r && ticks > 0)
        writeTick(*r, ticks);
}

void bf2ClientRecordEffect(void* bundle)
{
    Recorder* const r = recorder();
    if (!r)
        return;
    const world::IObject* const effect = static_cast<const world::IObject*>(bundle);
    EffectRow row = {};
    row.object = idOf(effect);
    row.name = r->names.of(effect->getTemplate()->getName());
    row.parent = idOf(effect->getParent());
    copy(row.place, effect->getAbsoluteTransformation());
    r->effects.add(row.bytes());
}

void bf2ClientRecordSound(const char* file, int index, const float* position)
{
    Recorder* const r = recorder();
    if (!r)
        return;
    SoundRow row = {};
    row.file = r->names.of(file);
    row.sample = static_cast<std::uint32_t>(index);
    row.placed = position != nullptr;
    if (position)
        std::memcpy(row.place, position, sizeof row.place);
    r->sounds.add(row.bytes());
}

void bf2ClientRecordDrawn(void* drawn)
{
    Recorder* const r = recorder();
    if (!r || !r->listDrawn)
        return;
    const world::IObject* const object = static_cast<const world::IObject*>(drawn);
    DrawnRow row = {};
    row.object = idOf(object);
    row.network = networkId(object);
    row.name = object->getTemplate() ? r->names.of(object->getTemplate()->getName()) : kNone;
    copy(row.place, object->getVisualAbsoluteTransformation());
    r->drawn.add(row.bytes());
}

void bf2ClientRecordFrame()
{
    Recorder* const r = recorder();
    if (!r || !game || !g_renderer)
        return;
    dx9rend::IRenderView* const view = static_cast<dx9rend::IRenderer*>(g_renderer)->getRenderView();
    const std::chrono::steady_clock::duration since = std::chrono::steady_clock::now() - r->started;
    FrameRow row = {};
    row.microseconds =
        static_cast<std::uint32_t>(std::chrono::duration_cast<std::chrono::microseconds>(since).count());
    copy(row.place, *view->getViewMatrixPtr());
    row.openingAngle = view->getFov();
    row.aspect = view->getAspect();
    row.nearPlane = view->getNearPlane();
    row.farPlane = view->getFarPlane();
    const Bytes drawn = r->drawn.take();
    r->frames.add(row.bytes(r->listDrawn ? &drawn : nullptr));

    const unsigned int tick = static_cast<unsigned int>(WorldPref::getTickCount());
    // A level that loads sets the count of ticks back to zero.
    r->listDrawn = tick >= r->nextDrawnTick || tick + kTicksPerDrawnFrame < r->nextDrawnTick;
    if (r->listDrawn)
        r->nextDrawnTick = tick - tick % kTicksPerDrawnFrame + kTicksPerDrawnFrame;
}

void bf2ClientRecordEnd()
{
    if (Recorder* const r = recorder())
        close(*r, true);
}

} // extern "C"
