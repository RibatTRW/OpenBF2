// [CHOSEN, not recovered] The server half of the local bridge: a client written in Blood plays on
// this server through one Unix datagram socket, while the server keeps movement, bullets, damage,
// bots and score. Off unless BF2_BLOOD_BRIDGE names a socket path. Layout: README.md.

#include "BloodBridge.h"
#include "Wire.h"

#include "../BF2/AI/AIDLL/AI/Main/CommonSingletonServer.h"
#include "../BF2/AI/AIInterface/BFKnowledge/BFCollisionHandler.h"
#include "../BF2/Core/EventManager.h"
#include "../BF2/Core/Ids.h"
#include "../BF2/Game/Common/PlayerAction.h"
#include "../BF2/Game/GameEvents/CreatePlayerEvent.h"
#include "../BF2/Game/GameLogic/ActionBuffer.h"
#include "../BF2/Game/GameLogic/GameLogicCollision.h"
#include "../BF2/Game/GameLogic/ScoreSystem/ScoreManager.h"
#include "../BF2/Game/GameLogic/ServerGameLogic.h"
#include "../BF2/Game/GameLogic/SpawnSystem/SpawnGroup.h"
#include "../BF2/Game/GameLogic/SpawnSystem/SpawnManager.h"
#include "../BF2/Game/IGame.h"
#include "../BF2/Game/IGameLogic.h"
#include "../BF2/Game/Objects/Game/Kit.h"
#include "../BF2/Game/Objects/Game/Soldier.h"
#include "../BF2/Game/Objects/GameLogicComp/IArmorGLComp.h"
#include "../BF2/Game/Objects/ICameraObject.h"
#include "../BF2/Game/Objects/IControlPoint.h"
#include "../BF2/Game/Objects/IControlPointTemplate.h"
#include "../BF2/Game/Objects/IObject.h"
#include "../BF2/Game/Objects/IPlayer.h"
#include "../BF2/Game/Objects/IWeaponObject.h"
#include "../BF2/Game/Objects/ObjectLayoutAccess.h"
#include "../BF2/Game/Objects/ObjectTemplate.h"
#include "../BF2/Game/Objects/Projectiles/GenericProjectile.h"
#include "../BF2/Game/Python/PyRef.h"
#include "../BF2/Game/Python/PythonHost.h"
#include "../BF2/Game/Utility/Vars.h"
#include "../BF2/Core/System.h"
#include "../BF2/IO/Input/PlayerInput.h"
#include "../BF2/IO/Network/INetworkable.h"
#include "../BF2/IO/Network/NetworkManager.h"
#include "../BF2/Math/Mat4.h"
#include "../BF2/Physics/HeightmapCluster.h"
#include "../BF2/Physics/IPhysicsNode.h"
#include "../BF2/Physics/SoldierResponse.h"
#include "../BF2/Scene/Object/ObjectManager.h"
#include "../BF2/Scene/Object/ObjectPredicator.h"
#include "../BF2/Scene/Object/ObjectTypes/Game/IPlayerControlObject.h"
#include "../BF2/Scene/Object/ObjectUtil.h"
#include "../BF2/Scene/Object/PlayerManager.h"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

namespace dice {
namespace hfe {
extern IBase* spawnManager;
namespace world { extern IBase* scoreManager; extern IBase* heightmapCluster; }
} // namespace hfe
} // namespace dice

namespace bloodbridge {
namespace {

using namespace dice::hfe;

// Half a second at 30 ticks a second. A client that stops sending must not leave the player
// running, so the last message counts only this long.
const unsigned int kInputLifetimeTicks = 15;
const unsigned int kTableIntervalTicks = 30;
const std::size_t kNamesPerMessage = 8 * 1024;
// ObjectCache keeps soldiers, vehicles and grenades built ahead of use in the world, at its origin.
const unsigned int kInObjectCache = 0x20;

// More than a tick can hold; past it the client is not reading, and old news helps nobody.
const std::size_t kEventsKept = 64;
const std::size_t kImpactsKept = 256;

struct Event
{
    std::uint32_t tick;
    EventKind kind;
    std::uint8_t own;
    std::uint8_t team;
    std::uint8_t victimTeam;
    std::uint16_t killer;
    std::uint16_t victim;
    std::uint16_t weapon;
};

struct Impact
{
    std::uint32_t tick;
    ImpactKind kind;
    std::uint8_t how;
    std::uint16_t round;
    std::uint16_t own;
    std::uint16_t other;
    Vec3 at;
    Vec3 normal;
    Vec3 direction;
};

// A round with a network id, which is one that may blow up: a grenade or a rocket.
struct Flight
{
    std::uint16_t name;
    std::uint16_t explosive;
    Vec3 at;
};

struct Bridge
{
    int socket = -1;
    std::string path;
    std::FILE* log = nullptr;

    bool linked = false;
    sockaddr_un client = {};
    socklen_t clientSize = 0;

    int playerId = -1;
    Input input = {};
    bool haveInput = false;
    unsigned int inputTick = 0;
    std::uint32_t pressed = 0;
    std::uint32_t tapped = 0;
    std::uint8_t weaponSlot = 0;
    float yawSeen = 0.0f;
    float pitchSeen = 0.0f;
    float yawOwed = 0.0f;
    float pitchOwed = 0.0f;
    bool wasAlive = false;

    std::map<std::string, std::uint16_t> nameIndex;
    std::vector<std::string> names;
    std::size_t namesSent = 0;
    std::vector<std::uint8_t> flagsSent;
    std::vector<std::uint8_t> spawnPointsSent;
    std::vector<std::uint8_t> kitsSent;
    std::vector<std::uint8_t> ownTeamSent;
    unsigned int tablesTick = 0;

    std::vector<Event> events;
    bool roundEnded = false;

    std::vector<Impact> impacts;
    std::map<std::uint16_t, Flight> flights;
    const world::IObject* lastRound = nullptr;
    unsigned int lastRoundTick = 0;

    unsigned long rejected = 0;
};

Bridge* openBridge()
{
    const char* path = std::getenv("BF2_BLOOD_BRIDGE");
    if (!path || !*path)
        return nullptr;

    sockaddr_un address = {};
    address.sun_family = AF_UNIX;
    if (std::strlen(path) >= sizeof address.sun_path)
    {
        std::fprintf(stderr, "[bridge] BF2_BLOOD_BRIDGE is longer than a socket path may be; the bridge is off\n");
        return nullptr;
    }
    std::strcpy(address.sun_path, path);

    const int fd = ::socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0)
    {
        std::fprintf(stderr, "[bridge] cannot open a socket: %s; the bridge is off\n", std::strerror(errno));
        return nullptr;
    }
    // A server that was killed leaves its socket file behind, and bind refuses an existing one. Any
    // other file at the path is not ours to delete, so bind refuses it and says so.
    struct stat existing = {};
    if (::lstat(path, &existing) == 0 && S_ISSOCK(existing.st_mode))
        ::unlink(path);
    if (::bind(fd, reinterpret_cast<const sockaddr*>(&address), sizeof address) != 0)
    {
        std::fprintf(stderr, "[bridge] cannot bind %s: %s; the bridge is off\n", path, std::strerror(errno));
        ::close(fd);
        return nullptr;
    }

    Bridge* bridge = new Bridge;
    bridge->socket = fd;
    bridge->path = path;
    if (const char* log = std::getenv("BF2_BLOOD_BRIDGE_LOG"))
        bridge->log = std::fopen(log, "w");
    std::fprintf(stderr, "[bridge] waiting for a client in Blood on %s; server and bots in C++\n", path);
    return bridge;
}

Bridge* bridge()
{
    static Bridge* const instance = openBridge();
    return instance;
}

bool inGame()
{
    return game && gameLogic && world::playerManager && spawnManager && io::networkManager;
}

// Null before the player joins. A bot can hold the id once a player has left it.
world::IPlayer* ownPlayer(const Bridge& b)
{
    world::IPlayer* player = b.playerId < 0 ? nullptr : world::playerManager->getPlayerFromId(b.playerId);
    return player && !player->getIsAIPlayer() ? player : nullptr;
}

// Sending

bool send(Bridge& b, const std::vector<std::uint8_t>& bytes)
{
    if (!b.linked)
        return false;
    const ssize_t sent = ::sendto(b.socket, bytes.data(), bytes.size(), MSG_DONTWAIT | MSG_NOSIGNAL,
                                  reinterpret_cast<const sockaddr*>(&b.client), b.clientSize);
    if (sent == static_cast<ssize_t>(bytes.size()))
        return true;
    // The simulation never waits for a slow client; the next tick's state replaces this one.
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == ENOBUFS)
        return false;
    std::fprintf(stderr, "[bridge] link lost: %s\n", std::strerror(errno));
    b.linked = false;
    b.haveInput = false;
    return false;
}

std::uint16_t nameOf(Bridge& b, const std::string& name)
{
    const std::map<std::string, std::uint16_t>::const_iterator known = b.nameIndex.find(name);
    if (known != b.nameIndex.end())
        return known->second;
    if (b.names.size() >= kNoId)
        return kNoId;
    const std::uint16_t index = static_cast<std::uint16_t>(b.names.size());
    b.names.push_back(name);
    b.nameIndex[name] = index;
    return index;
}

// Names are found while other messages are written, so the new ones go out first. False means a
// message that uses them must not go out yet.
bool sendNewNames(Bridge& b)
{
    while (b.namesSent < b.names.size())
    {
        Writer w(kNames);
        w.u16(static_cast<std::uint16_t>(b.namesSent));
        const std::size_t count = w.reserveU16();
        std::uint16_t n = 0;
        while (b.namesSent + n < b.names.size() && w.bytes().size() < kNamesPerMessage)
            w.text(b.names[b.namesSent + n++]);
        w.setU16(count, n);
        if (!send(b, w.bytes()))
            return false;
        b.namesSent += n;
    }
    return true;
}

void sendIfChanged(Bridge& b, const Writer& w, std::vector<std::uint8_t>& last)
{
    if (w.bytes() != last && sendNewNames(b) && send(b, w.bytes()))
        last = w.bytes();
}

void position(Writer& w, const Vec3& p)
{
    w.f32(p.x);
    w.f32(p.y);
    w.f32(p.z);
}

world::IControlPoint* controlPoint(world::IObject* object)
{
    return object ? static_cast<world::IControlPoint*>(object->queryInterface(world::IID_IControlPoint)) : nullptr;
}

void sendTables(Bridge& b)
{
    const std::map<unsigned int, world::IObject*>& points = *gameLogic->getControlPointMap();

    Writer flags(kFlags);
    flags.u8(static_cast<std::uint8_t>(points.size()));
    std::map<unsigned int, std::uint8_t> flagIndex;
    for (std::map<unsigned int, world::IObject*>::const_iterator it = points.begin(); it != points.end(); ++it)
    {
        std::string name;
        if (world::IObjectTemplate* t = const_cast<world::IObjectTemplate*>(it->second->getTemplate()))
            if (world::IControlPointTemplate* cp = static_cast<world::IControlPointTemplate*>(
                    t->queryInterface(world::IID_IControlPointTemplate)))
                name = cp->getControlPointName();
        flagIndex[it->first] = static_cast<std::uint8_t>(flagIndex.size());
        flags.u16(static_cast<std::uint16_t>(it->first));
        flags.u16(nameOf(b, name));
        position(flags, it->second->getAbsolutePosition());
    }
    sendIfChanged(b, flags, b.flagsSent);

    const world::IPlayer* player = ownPlayer(b);
    const int team = player ? player->getTeam() : 0;
    Writer spawns(kSpawnPoints);
    const std::size_t spawnCount = spawns.reserveU16();
    std::uint16_t n = 0;
    const std::map<int, ISpawnGroup*>& groups = static_cast<SpawnManager*>(spawnManager)->getSpawnGroups();
    for (std::map<int, ISpawnGroup*>::const_iterator it = groups.begin(); it != groups.end(); ++it)
    {
        ISpawnGroup* group = it->second;
        // Only what this player can choose now, so the list also tells the client its own team.
        if (!group || group->getTeam() != team || !group->getActive(false) || group->getSquad() > 0)
            continue;
        const std::map<unsigned int, std::uint8_t>::const_iterator flag = flagIndex.find(group->getControlPointId());
        spawns.u16(static_cast<std::uint16_t>(it->first));
        spawns.u8(static_cast<std::uint8_t>(group->getTeam()));
        spawns.u8(flag == flagIndex.end() ? 0xFF : flag->second);
        position(spawns, group->getPos());
        ++n;
    }
    spawns.setU16(spawnCount, n);
    sendIfChanged(b, spawns, b.spawnPointsSent);

    Writer kits(kKits);
    const std::size_t kitCount = kits.reserveU16();
    n = 0;
    for (int side = 1; side <= 2; ++side)
        for (int kit = 0; kit < 7; ++kit)
        {
            const std::string name = gameLogic->getKitTemplateString(side, kit);
            if (name.empty())
                continue;
            kits.u8(static_cast<std::uint8_t>(side));
            kits.u8(static_cast<std::uint8_t>(kit));
            kits.u16(nameOf(b, name));
            ++n;
        }
    kits.setU16(kitCount, n);
    sendIfChanged(b, kits, b.kitsSent);
}

world::IObject* activeWeaponObject(world::IObject* vehicle)
{
    world::IPlayerControlObject* control = vehicle
        ? static_cast<world::IPlayerControlObject*>(vehicle->queryInterface(world::IID_IPlayerControlObject))
        : nullptr;
    for (int slot = 0; control && slot < 3; ++slot)
        if (world::IObject* weapon = control->getActiveWeapon(slot))
            return weapon;
    return nullptr;
}

world::IWeaponObject* activeWeapon(world::IObject* vehicle)
{
    world::IObject* weapon = activeWeaponObject(vehicle);
    return weapon ? static_cast<world::IWeaponObject*>(weapon->queryInterface(world::IID_IWeaponObject)) : nullptr;
}

std::uint16_t networkId(world::IObject* object)
{
    io::INetworkable* networkable = object ? object->getNetworkable() : nullptr;
    return networkable ? static_cast<std::uint16_t>(networkable->m_networkableId) : kNoId;
}

float hitPoints(world::IObject* object)
{
    world::IArmorGLComp* armor = static_cast<world::IArmorGLComp*>(object->getArmorComponent());
    return armor ? armor->getHitPoints() : 0.0f;
}

// The game's scripts write a rotation as yaw/pitch/roll; getRotationZXY gives it reversed and negated.
void rotation(float (&out)[3], const Mat4& m)
{
    float z, x, y;
    getRotationZXY(m, z, x, y);
    out[0] = -y;
    out[1] = -x;
    out[2] = -z;
}

// The ground-contact byte is protected, and only the engine's own classes are its friends. A
// derived class may form the member pointer, which reads it without editing that header.
struct GroundContact : world::SoldierResponsePhysics
{
    static bool of(const world::SoldierResponsePhysics& response) { return response.*(&GroundContact::m_byteFA); }
};

bool inAir(world::IObject* soldier)
{
    const world::SoldierResponsePhysics* response = static_cast<world::SoldierResponsePhysics*>(
        static_cast<world::IResponsePhysics*>(world::object_detail::LayoutAccess::responsePhysics(soldier)));
    return response && !GroundContact::of(*response);
}

// The kit's number is protected too; see GroundContact.
struct KitNumber : world::Kit
{
    static int of(const world::Kit& kit) { return kit.*(&KitNumber::m_geomIndex); }
};

// The pitch that Soldier::updateThirdPersonAnimations bends the upper body by, before its limits.
float aimPitch(world::Soldier& soldier)
{
    world::ICameraObject* camera = soldier.getSoldierCamera();
    world::IObject* object = camera ? static_cast<world::IObject*>(camera->queryInterface(world::IID_IObject)) : nullptr;
    if (!object || soldier.getPose() == world::SoldierPose_Swim)
        return 0.0f;
    const Mat4& eye = object->getAbsoluteTransformation();
    const Mat4& body = soldier.getAbsoluteTransformation();
    const float sine = body.m[5] * eye.m[9] + body.m[4] * eye.m[8] + body.m[6] * eye.m[10];
    return std::asin(std::fmax(-1.0f, std::fmin(1.0f, sine))) * -57.295776f;
}

struct Outfit
{
    std::string kit;
    int kitNumber;
    std::string weapon;
    float aim;
    int zoom;
};

// The names are empty for the dead: they have dropped both, and the engine reads neither from them.
Outfit outfitOf(world::Soldier& soldier)
{
    Outfit o = { "", 0, "", aimPitch(soldier), 0 };
    if (hitPoints(&soldier) <= 0.0f)
        return o;
    if (world::Kit* kit = soldier.getKit())
    {
        o.kit = kit->getTemplate()->getName();
        o.kitNumber = KitNumber::of(*kit);
    }
    if (world::IObject* weapon = soldier.getActiveWeapon(0))
    {
        o.weapon = weapon->getTemplate()->getName();
        if (world::IWeaponObject* held = static_cast<world::IWeaponObject*>(weapon->queryInterface(world::IID_IWeaponObject)))
            o.zoom = held->getZoom();
    }
    return o;
}

std::uint8_t byte(int v) { return static_cast<std::uint8_t>(v < 0 ? 0 : v > 255 ? 255 : v); }

world::Soldier* soldierOf(world::IObject* object)
{
    return static_cast<world::Soldier*>(static_cast<world::ISoldier*>(object->queryInterface(world::IID_ISoldier)));
}

void writeEntity(Bridge& b, Writer& w, std::uint16_t id, EntityKind kind, world::IObject* object,
                 world::IPlayer* occupant)
{
    int team = 0;
    std::uint16_t flags = 0;
    const Mat4* look = &object->getAbsoluteTransformation();
    Entity e = {};
    e.soldier.kit = e.soldier.weapon = kNoId;

    if (kind != kProjectile)
    {
        world::IPlayerControlObject* control =
            static_cast<world::IPlayerControlObject*>(object->queryInterface(world::IID_IPlayerControlObject));
        if (control)
            team = control->getTeam();
    }
    if (occupant)
    {
        team = occupant->getTeam();
        if (occupant->getFiringState())
            flags |= kFiring;
        if (occupant->getSprintState())
            flags |= kSprinting;
    }
    if (kind == kSoldier)
    {
        if (world::Soldier* soldier = soldierOf(object))
        {
            if (soldier->getPose() == world::SoldierPose_Crouch)
                flags |= kCrouching;
            if (soldier->getPose() == world::SoldierPose_Prone)
                flags |= kProne;
            const Outfit o = outfitOf(*soldier);
            if (!o.kit.empty())
                e.soldier.kit = nameOf(b, o.kit);
            e.soldier.kitNumber = byte(o.kitNumber);
            if (!o.weapon.empty())
                e.soldier.weapon = nameOf(b, o.weapon);
            e.soldier.aim = o.aim;
            e.soldier.zoom = byte(o.zoom);
        }
        if (inAir(object))
            flags |= kInAir;
        if (occupant && occupant->getDefaultVehicle() == object)
        {
            if (world::IWeaponObject* weapon = activeWeapon(occupant->getVehicle()))
                if (weapon->isReloading())
                    flags |= kReloading;
            // A soldier's body never pitches, and turns after the head when standing still.
            if (world::ICameraObject* camera = occupant->getCamera())
                look = &camera->getTransformation(0.0f);
        }
    }

    e.id = id;
    e.kind = kind;
    e.team = static_cast<std::uint8_t>(team);
    e.flags = flags;
    e.name = nameOf(b, object->getTemplate()->getName());
    const Vec3& p = object->getAbsolutePosition();
    e.position[0] = p.x;
    e.position[1] = p.y;
    e.position[2] = p.z;
    rotation(e.rotation, *look);
    e.health = hitPoints(object);
    writeEntity(w, e);
}

void writeOwnPlayer(Bridge& b, Writer& w, world::IPlayer* player)
{
    world::IObject* soldier = player ? player->getDefaultVehicle() : nullptr;
    world::IObject* vehicle = player ? player->getVehicle() : nullptr;
    const bool alive = player && player->getIsAlive() && !player->getIsManDown();
    w.u16(networkId(soldier));
    w.u8(alive ? 1 : 0);
    w.f32(soldier ? hitPoints(soldier) : 0.0f);

    world::IWeaponObject* weapon = alive ? activeWeapon(vehicle) : nullptr;
    const int magazine = weapon ? weapon->getAmmoInMag(0) : 0;
    const int spare = weapon ? weapon->getCurrentNrOfMags() - 1 : 0;
    world::IObject* weaponObject = alive ? activeWeaponObject(vehicle) : nullptr;
    w.u16(static_cast<std::uint16_t>(magazine > 0 ? magazine : 0));
    w.u16(static_cast<std::uint16_t>(spare > 0 ? spare : 0));
    w.u16(weaponObject ? nameOf(b, weaponObject->getTemplate()->getName()) : kNoId);

    const float wait = player && !alive ? player->getTimeToSpawn() : 0.0f;
    const bool canSpawn = player && !alive && wait <= 0.0f && gameLogic->getGameStatus() == GameStatus_Playing &&
        static_cast<ServerGameLogic*>(gameLogic)->getNumberOfTickets(
            static_cast<unsigned int>(player->getTeam())) > 0;
    w.u8(canSpawn ? 1 : 0);
    w.f32(wait > 0.0f ? wait : 0.0f);
}

void noteEndings(Bridge& b, std::map<std::uint16_t, Flight>& now);

void sendState(Bridge& b)
{
    ServerGameLogic* logic = static_cast<ServerGameLogic*>(gameLogic);

    Writer w(kState);
    w.u32(static_cast<std::uint32_t>(WorldPref::getTickCount()));
    w.u16(static_cast<std::uint16_t>(logic->getNumberOfTickets(1)));
    w.u16(static_cast<std::uint16_t>(logic->getNumberOfTickets(2)));

    const std::map<unsigned int, world::IObject*>& points = *gameLogic->getControlPointMap();
    w.u8(static_cast<std::uint8_t>(points.size()));
    for (std::map<unsigned int, world::IObject*>::const_iterator it = points.begin(); it != points.end(); ++it)
    {
        world::IControlPoint* point = controlPoint(it->second);
        w.u8(static_cast<std::uint8_t>(point ? point->getTeam() : 0));
    }

    writeOwnPlayer(b, w, ownPlayer(b));

    std::map<world::IObject*, world::IPlayer*> occupants;
    const std::list<world::IPlayer*>& players = world::playerManager->getPlayers();
    for (std::list<world::IPlayer*>::const_iterator it = players.begin(); it != players.end(); ++it)
    {
        if (world::IObject* soldier = (*it)->getDefaultVehicle())
            occupants[soldier] = *it;
        if (world::IObject* vehicle = (*it)->getVehicle())
            occupants.insert(std::make_pair(world::getRootParent(vehicle), *it));
    }

    std::map<std::uint16_t, Flight> flights;
    const std::size_t count = w.reserveU16();
    std::uint16_t n = 0;
    const std::map<unsigned short, world::IObject*>& objects = io::networkManager->getObjectMap();
    for (std::map<unsigned short, world::IObject*>::const_iterator it = objects.begin(); it != objects.end(); ++it)
    {
        world::IObject* object = it->second;
        if (!object || !object->getTemplate() || object->isObjectDestroyed() || object->getFlags() & kInObjectCache)
            continue;
        if (object->getTemplate()->getClassID() == world::CID_FreeCameraTemplate)
            continue;
        EntityKind kind;
        if (object->getTemplate()->getClassID() == world::CID_SoldierTemplate)
            kind = kSoldier;
        else if (object->queryInterface(world::IID_IProjectileObject))
            kind = kProjectile;
        // A turret or a seat is a control object of its own; the client draws whole vehicles.
        else if (object->queryInterface(world::IID_IPlayerControlObject) && world::getRootParent(object) == object)
            kind = kVehicle;
        else
            continue;
        const std::map<world::IObject*, world::IPlayer*>::const_iterator who = occupants.find(object);
        writeEntity(b, w, it->first, kind, object, who == occupants.end() ? nullptr : who->second);
        ++n;
        if (kind == kProjectile)
        {
            const Flight f = { nameOf(b, object->getTemplate()->getName()),
                               static_cast<std::uint16_t>(static_cast<world::GenericProjectile*>(
                                   static_cast<world::IProjectileObject*>(object->queryInterface(world::IID_IProjectileObject)))
                                   ->getExplosionMaterial()),
                               object->getAbsolutePosition() };
            flights[it->first] = f;
        }
    }
    w.setU16(count, n);
    noteEndings(b, flights);

    if (sendNewNames(b))
        send(b, w.bytes());
}

// Events

bool wantsEvents(const Bridge& b)
{
    return b.linked && b.haveInput && b.input.buttons & kButtonSendEvents;
}

void note(Bridge& b, EventKind kind, std::uint8_t own, int team, int victimTeam, std::uint16_t killer,
          std::uint16_t victim, std::uint16_t weapon)
{
    if (!wantsEvents(b) || b.events.size() >= kEventsKept)
        return;
    const Event e = { static_cast<std::uint32_t>(WorldPref::getTickCount()), kind, own,
                      static_cast<std::uint8_t>(team), static_cast<std::uint8_t>(victimTeam), killer, victim, weapon };
    b.events.push_back(e);
}

// Scripts see wrappers: a player's holds its id as `index`, an object's its template's name as
// `templateName`. Python's None has neither, which stands for nobody and nothing.
world::IPlayer* scriptPlayer(PyObject* wrapper)
{
    PyObject* const index = wrapper ? PyObject_GetAttrString(wrapper, const_cast<char*>("index")) : nullptr;
    const long id = index && PyInt_Check(index) ? PyInt_AsLong(index) : -1;
    Py_XDECREF(index);
    PyErr_Clear();
    return id < 0 ? nullptr : world::playerManager->getPlayerFromId(static_cast<int>(id));
}

std::string scriptTemplate(PyObject* wrapper)
{
    PyObject* const name = wrapper ? PyObject_GetAttrString(wrapper, const_cast<char*>("templateName")) : nullptr;
    const std::string text = name && PyString_Check(name) ? PyString_AsString(name) : "";
    Py_XDECREF(name);
    PyErr_Clear();
    return text;
}

// PlayerKilled(victim, attacker, weapon, assists, vehicle)
PyObject* onPlayerKilled(PyObject*, PyObject* args)
{
    Bridge* b = bridge();
    if (b && inGame() && PyTuple_Check(args) && PyTuple_Size(args) == 5)
        if (world::IPlayer* victim = scriptPlayer(PyTuple_GetItem(args, 0)))
        {
            world::IPlayer* const killer = scriptPlayer(PyTuple_GetItem(args, 1));
            // A vehicle that kills by itself, such as one that drives over somebody, comes without a weapon.
            std::string weapon = scriptTemplate(PyTuple_GetItem(args, 2));
            if (weapon.empty())
                weapon = scriptTemplate(PyTuple_GetItem(args, 4));
            const world::IPlayer* const own = ownPlayer(*b);
            const int part = (own && killer == own ? kDidIt : 0) | (own && victim == own ? kDied : 0);
            note(*b, kKill, static_cast<std::uint8_t>(part), killer ? killer->getTeam() : 0, victim->getTeam(),
                 killer ? nameOf(*b, killer->getName()) : kNoId, nameOf(*b, victim->getName()),
                 weapon.empty() ? kNoId : nameOf(*b, weapon));
        }
    Py_INCREF(Py_None);
    return Py_None;
}

// The engine tells only scripts of every kill: its own kill message leaves out suicides. Handlers go
// when the script host restarts, so this asks again and again; the host ignores a repeat of the same
// function, and the function is kept in the host's module so that it goes with it.
void listenForKills()
{
    static PyMethodDef method = { const_cast<char*>("bloodBridgeKill"), onPlayerKilled, METH_VARARGS, nullptr };
    if (!Py_IsInitialized())
        return;
    PyObject* const host = PyImport_ImportModule(const_cast<char*>("host"));
    if (host)
    {
        if (!PyObject_HasAttrString(host, method.ml_name))
            if (PyObject* const created = PyCFunction_New(&method, nullptr))
            {
                PyObject_SetAttrString(host, method.ml_name, created);
                Py_DECREF(created);
            }
        PyObject* const listener = PyObject_GetAttrString(host, method.ml_name);
        PyObject* const done = listener
            ? PyObject_CallMethod(host, const_cast<char*>("registerHandler"), const_cast<char*>("sOi"),
                                  "PlayerKilled", listener, 1)
            : nullptr;
        Py_XDECREF(done);
        Py_XDECREF(listener);
        Py_DECREF(host);
    }
    PyErr_Clear();
}

void sendEvents(Bridge& b)
{
    // Reading the mark clears it, so it is read once a tick and also when nobody asks.
    world::IPlayer* const own = ownPlayer(b);
    if (own && own->getHitIndicator())
        note(b, kHit, kDidIt, own->getTeam(), 0, nameOf(b, own->getName()), kNoId, kNoId);

    const bool ended = gameLogic->getGameStatus() == GameStatus_EndGame;
    if (ended && !b.roundEnded && world::scoreManager)
        note(b, kRoundEnd, 0, static_cast<world::IScoreManager*>(world::scoreManager)->getWinner(), 0, kNoId,
             kNoId, kNoId);
    b.roundEnded = ended;

    if (!wantsEvents(b))
    {
        b.events.clear();
        return;
    }
    if (own)
    {
        Writer team(kOwnTeam);
        team.u8(static_cast<std::uint8_t>(own->getTeam()));
        sendIfChanged(b, team, b.ownTeamSent);
    }
    std::size_t sent = 0;
    while (sent < b.events.size() && sendNewNames(b))
    {
        const Event& e = b.events[sent];
        Writer w(kEvent);
        w.u32(e.tick);
        w.u8(e.kind);
        w.u8(e.own);
        w.u8(e.team);
        w.u8(e.victimTeam);
        w.u16(e.killer);
        w.u16(e.victim);
        w.u16(e.weapon);
        if (!send(b, w.bytes()))
            break;
        ++sent;
    }
    b.events.erase(b.events.begin(), b.events.begin() + static_cast<std::ptrdiff_t>(sent));
}

// Impacts

bool wantsImpacts(const Bridge& b)
{
    return b.linked && b.haveInput && b.input.buttons & kButtonSendImpacts;
}

// Lets a ray meet one object alone, or everything but one.
struct RayFilter : world::ObjectPredicator
{
    const world::IObject* only = nullptr;
    const world::IObject* except = nullptr;
    bool predicate(world::IObject* object) override { return object != except && (!only || object == only); }
    unsigned int getFlags() const override { return 0; }
    bool performCulling(world::IObject*) override { return true; }
};

struct Surface
{
    Vec3 normal;
    int material;
};

// The collision handler is told where a round struck and what, but not the surface. A ray of a metre
// through the point asks the same collision meshes again; it starts outside, since they have one side.
Surface surfaceAt(const Vec3& at, const Vec3& direction, RayFilter& filter, bool terrain)
{
    Surface s = { { 0.0f, 1.0f, 0.0f }, 0 };
    const Vec3 from = { at.x - direction.x * 0.5f, at.y - direction.y * 0.5f, at.z - direction.z * 0.5f };
    world::IObject* hit = nullptr;
    Vec3 point, normal;
    int part = -1;
    if (world::objectManager->intersectLine(hit, point, normal, part, from, direction, &filter, true, false, false,
                                            true, 0) && hit)
    {
        s.normal = normal;
        // The ray leaves a soldier's part as it was.
        s.material = part < 0 ? hit->getMaterial() : part;
    }
    else if (terrain && world::heightmapCluster)
    {
        unsigned char ground = 0;
        static_cast<world::IHeightmapCluster*>(world::heightmapCluster)
            ->getHeightAndNormalInWorldCoords(at.x, at.z, s.normal, ground);
        s.material = ground;
    }
    return s;
}

Vec3 unit(const Vec3& v)
{
    const float size = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    const Vec3 down = { 0.0f, -1.0f, 0.0f };
    const Vec3 out = { v.x / size, v.y / size, v.z / size };
    return size > 0.001f && std::isfinite(size) ? out : down;
}

void noteLanding(Bridge& b, world::IObject* object, world::IObject* hit, const Vec3& at)
{
    if (!wantsImpacts(b) || b.impacts.size() >= kImpactsKept || !object)
        return;
    world::IObject* const root = world::getRootParent(object);
    world::GenericProjectile* const round = root
        ? static_cast<world::GenericProjectile*>(
              static_cast<world::IProjectileObject*>(root->queryInterface(world::IID_IProjectileObject)))
        : nullptr;
    const unsigned int tick = static_cast<unsigned int>(WorldPref::getTickCount());
    // The engine marks the round when it plays the impact, and plays none for ten ticks after that.
    if (!round || round->getPlayedImpactEffectAtTick() != tick || (b.lastRound == root && b.lastRoundTick == tick))
        return;
    b.lastRound = root;
    b.lastRoundTick = tick;
    const world::IPhysicsNode* const node =
        static_cast<world::IPhysicsNode*>(world::object_detail::LayoutAccess::physicsNode(root));
    const Vec3 still = { 0.0f, 0.0f, 0.0f };
    const Vec3 direction = unit(node ? node->getPositionalSpeed() : still);
    RayFilter filter;
    filter.only = hit;
    filter.except = root;
    const Surface s = surfaceAt(at, direction, filter, !hit);
    const int own = root->getMaterial();
    // As serverHandleCollisionForProjectile decides it: 0 goes in, 1 bounces off.
    int how = round->getDefaultCollisionType(s.material);
    float lost = 0.0f;
    if (!how)
        how = world::GameLogicCollision::calculateCollisionType(s.normal, direction, own, s.material, lost) ? 1 : 0;
    const Impact i = { tick, kLanded, static_cast<std::uint8_t>(how), nameOf(b, root->getTemplate()->getName()),
                       static_cast<std::uint16_t>(own), static_cast<std::uint16_t>(s.material), at, s.normal, direction };
    b.impacts.push_back(i);
}

// Called with the rounds in flight after a tick. One that was there a tick ago has blown up or burnt out;
// its template tells the client which effect that has.
void noteEndings(Bridge& b, std::map<std::uint16_t, Flight>& now)
{
    for (std::map<std::uint16_t, Flight>::const_iterator it = b.flights.begin(); it != b.flights.end(); ++it)
    {
        const std::map<std::uint16_t, Flight>::const_iterator still = now.find(it->first);
        if ((still != now.end() && still->second.name == it->second.name) || b.impacts.size() >= kImpactsKept)
            continue;
        const Flight& f = it->second;
        const Vec3 down = { 0.0f, -1.0f, 0.0f };
        RayFilter filter;
        const Surface s = surfaceAt(f.at, down, filter, true);
        const Impact i = { static_cast<std::uint32_t>(WorldPref::getTickCount()), kBlewUp, 0, f.name, f.explosive,
                           static_cast<std::uint16_t>(s.material), f.at, s.normal, down };
        b.impacts.push_back(i);
    }
    b.flights.swap(now);
}

void sendImpacts(Bridge& b)
{
    std::size_t sent = 0;
    while (sent < b.impacts.size() && wantsImpacts(b) && sendNewNames(b))
    {
        const Impact& i = b.impacts[sent];
        Writer w(kImpact);
        w.u32(i.tick);
        w.u8(i.kind);
        w.u8(i.how);
        w.u16(i.round);
        w.u16(i.own);
        w.u16(i.other);
        position(w, i.at);
        position(w, i.normal);
        position(w, i.direction);
        if (!send(b, w.bytes()))
            break;
        ++sent;
    }
    // An impact that waited is over; the next tick has its own.
    b.impacts.clear();
}

// Stands in front of the engine's own handler for the length of a step and passes everything on. The
// engine deletes whatever handler is set when the bots shut down, so this one takes the other with it.
class Watch : public ai::IBFCollisionHandler
{
public:
    explicit Watch(ai::IBFCollisionHandler* inner) : m_inner(inner) { ai::CommonSingletonServer::m_iBFCollisionHandler = this; }
    ~Watch() override
    {
        if (ai::CommonSingletonServer::m_iBFCollisionHandler == this)
            ai::CommonSingletonServer::m_iBFCollisionHandler = m_inner;
        delete m_inner;
        if (standing == this)
            standing = nullptr;
    }

    static void begin()
    {
        if (!standing)
            if (void* const now = ai::CommonSingletonServer::m_iBFCollisionHandler)
                standing = new Watch(static_cast<ai::IBFCollisionHandler*>(now));
    }
    static void end()
    {
        Watch* const w = standing;
        if (!w)
            return;
        if (ai::CommonSingletonServer::m_iBFCollisionHandler == w)
            ai::CommonSingletonServer::m_iBFCollisionHandler = w->m_inner;
        w->m_inner = nullptr;
        delete w;
    }

    void handleCollision(world::IObject* a, world::IObject* o, const Vec3& at) override
    {
        if (Bridge* const b = bridge())
            noteLanding(*b, a, o, at);
        m_inner->handleCollision(a, o, at);
    }
    int handleProjectileMiss(int a, world::IObject* object, int id, const Vec3& at) override
    {
        if (Bridge* const b = bridge())
            noteLanding(*b, object, nullptr, at);
        return m_inner->handleProjectileMiss(a, object, id, at);
    }

    void removeAllProjectiles() override { m_inner->removeAllProjectiles(); }
    int handleProjectileTimeout(world::IProjectileObject* p, world::IObject* o) override { return m_inner->handleProjectileTimeout(p, o); }
    int handleProjectileFire(const Vec3& from, world::IProjectileObject* p, world::IObject* w, world::IPlayer* by) override { return m_inner->handleProjectileFire(from, p, w, by); }
    void handleProjectileFire(world::IProjectileObject* p, world::IObject* w) override { m_inner->handleProjectileFire(p, w); }
    void handleProjectileDamage(world::IObject* t, float amount, int type, unsigned int id, Vec3 at) override { m_inner->handleProjectileDamage(t, amount, type, id, at); }
    void handleExplosionDamage(world::IObject* t, float amount, int type, unsigned int id, Vec3 at) override { m_inner->handleExplosionDamage(t, amount, type, id, at); }
    int handleIndirectProjectileHit(world::IPlayer* p, ai::IAIObject* o, const Vec3& at, int a) override { return m_inner->handleIndirectProjectileHit(p, o, at, a); }
    int handleIndirectProjectileHit(world::IPlayer* p, ai::IAIObject* o, int a, const Vec3& at, int c) override { return m_inner->handleIndirectProjectileHit(p, o, a, at, c); }
    int handleIndirectProjectileHit(world::IPlayer* p, ai::IAIObject* o, world::IProjectileObject* r, world::IObject* w, int a) override { return m_inner->handleIndirectProjectileHit(p, o, r, w, a); }
    void reset() override { m_inner->reset(); }
    void updateBotProjectiles() override { m_inner->updateBotProjectiles(); }
    void addBotProjectile(int id, world::IObject* o, const Vec3& at) override { m_inner->addBotProjectile(id, o, at); }
    void removeBotProjectile(int id) override { m_inner->removeBotProjectile(id); }
    bool botProjectilePassedPoint(int id) const override { return m_inner->botProjectilePassedPoint(id); }
    void botProjectilePrePostPoints(int id, Vec3& pre, Vec3& post) override { m_inner->botProjectilePrePostPoints(id, pre, post); }
    const Vec3& botProjectilePrePoint(int id) override { return m_inner->botProjectilePrePoint(id); }
    const Vec3& botProjectilePostPoint(int id) override { return m_inner->botProjectilePostPoint(id); }
    const Vec3& botProjectileTargetPoint(int id) override { return m_inner->botProjectileTargetPoint(id); }
    float botProjectileMaxHeight(int id) override { return m_inner->botProjectileMaxHeight(id); }

private:
    static Watch* standing;
    ai::IBFCollisionHandler* m_inner;
};

Watch* Watch::standing = nullptr;

void logSoldier(Bridge& b, world::IObject* soldier, const char* who)
{
    const Vec3& p = soldier->getAbsolutePosition();
    world::Soldier* object = soldierOf(soldier);
    const Outfit o = object ? outfitOf(*object) : Outfit();
    // The numbers' bits, so equal means equal and no rounding hides a difference.
    const float numbers[4] = { p.x, p.y, p.z, o.aim };
    std::uint32_t bits[4];
    std::memcpy(bits, numbers, sizeof bits);
    std::fprintf(b.log, "%d %u %u %u %u %s %d %s %u %d %s\n", static_cast<int>(WorldPref::getTickCount()),
                 static_cast<unsigned int>(networkId(soldier)), bits[0], bits[1], bits[2],
                 o.kit.empty() ? "-" : o.kit.c_str(), o.kitNumber, o.weapon.empty() ? "-" : o.weapon.c_str(), bits[3],
                 o.zoom, who);
}

// Written from the world, not from the message, so a test can compare the two. The living come from
// the list of players, which the message does not use, so a soldier it leaves out shows as missing.
void logSoldiers(Bridge& b)
{
    if (!b.log)
        return;
    std::set<world::IObject*> living;
    const std::list<world::IPlayer*>& players = world::playerManager->getPlayers();
    for (std::list<world::IPlayer*>::const_iterator it = players.begin(); it != players.end(); ++it)
    {
        world::IPlayer* player = *it;
        world::IObject* soldier = player->getIsAlive() ? player->getDefaultVehicle() : nullptr;
        if (soldier && living.insert(soldier).second)
            logSoldier(b, soldier, player->getIsAIPlayer() ? "bot" : "player");
    }
    const std::map<unsigned short, world::IObject*>& objects = io::networkManager->getObjectMap();
    for (std::map<unsigned short, world::IObject*>::const_iterator it = objects.begin(); it != objects.end(); ++it)
    {
        world::IObject* object = it->second;
        if (object && object->getTemplate() && object->getTemplate()->getClassID() == world::CID_SoldierTemplate &&
            !object->isObjectDestroyed() && !(object->getFlags() & kInObjectCache) && !living.count(object))
            logSoldier(b, object, "body");
    }
    std::fflush(b.log);
}

// Receiving

void forgetSentTables(Bridge& b)
{
    b.namesSent = 0;
    b.flagsSent.clear();
    b.spawnPointsSent.clear();
    b.kitsSent.clear();
    b.ownTeamSent.clear();
    b.tablesTick = 0;
}

void receive(Bridge& b)
{
    std::uint8_t bytes[256];
    for (;;)
    {
        sockaddr_un from = {};
        socklen_t fromSize = sizeof from;
        const ssize_t size = ::recvfrom(b.socket, bytes, sizeof bytes, MSG_DONTWAIT | MSG_TRUNC,
                                        reinterpret_cast<sockaddr*>(&from), &fromSize);
        if (size < 0)
            return;
        Input in;
        // A client that did not bind its socket has no address to answer.
        if (fromSize <= sizeof(sa_family_t) || !readInput(bytes, static_cast<std::size_t>(size), in))
        {
            if (++b.rejected == 1 || b.rejected % 1000 == 0)
                std::fprintf(stderr, "[bridge] refused %lu damaged client messages; the last had %zd bytes\n",
                             b.rejected, size);
            continue;
        }

        const bool sameClient = b.linked && fromSize == b.clientSize && std::memcmp(&from, &b.client, fromSize) == 0;
        if (!sameClient)
        {
            b.client = from;
            b.clientSize = fromSize;
            b.linked = true;
            b.haveInput = false;
            forgetSentTables(b);
            std::fprintf(stderr, "[bridge] linked to a client in Blood; server and bots in C++\n");
        }
        // Datagrams on a Unix socket keep their order, so an older number is a repeat.
        else if (b.haveInput && static_cast<std::int32_t>(in.sequence - b.input.sequence) <= 0)
            continue;

        if (b.haveInput)
        {
            b.yawOwed += in.yaw - b.yawSeen;
            b.pitchOwed += in.pitch - b.pitchSeen;
        }
        b.yawSeen = in.yaw;
        b.pitchSeen = in.pitch;
        // A choice is made once per press; held for several ticks it would undo itself.
        const std::uint32_t tapped = in.buttons & ~(b.haveInput ? b.input.buttons : 0);
        b.pressed |= in.buttons;
        b.tapped |= tapped;
        if (tapped & kButtonSendTables)
            forgetSentTables(b);
        b.input = in;
        b.haveInput = true;
        b.inputTick = static_cast<unsigned int>(WorldPref::getTickCount());
    }
}

// Joins the player the way GameServer joins one who connects, on an id no connection uses.
// GameServer::createPlayer cannot do it. It makes the player at the server's own keyboard, whose
// control map a dedicated server does not have, and it wants id 255: the bots count down from there
// and join first, and with the id taken it tries names without end.
world::IPlayer* join(Bridge& b, const std::string& name)
{
    int id = 254;
    while (id > 0 && world::playerManager->getPlayerFromId(id))
        --id;
    std::string free = name;
    for (int n = 2; world::playerManager->getPlayerFromName(free); ++n)
        free = name + "_" + std::to_string(n);
    world::IPlayer* player = world::playerManager->createPlayer(world::CID_Player, free, id);
    if (!player)
        return nullptr;
    io::networkManager->addNetworkable(player->getNetworkable(), static_cast<unsigned short>(id + 1));
    eventManager->postEvent(ECGame, 4, player, 0.0f);
    game->sendGameEventToAllConnected(new CreatePlayerEvent(player, true));
    player->setIsRemote(true);
    player->setIsConnected(true);
    // The game mode's scripts hear of every player who joins.
    python::PyRef args = python::buildArgs(player);
    python::pythonHost()->handleEvent(static_cast<ScriptEvent>(14), args.get());
    std::fprintf(stderr, "[bridge] %s joined as player %d\n", free.c_str(), id);
    b.playerId = id;
    return player;
}

world::IPlayer* joinedPlayer(Bridge& b)
{
    world::IPlayer* player = ownPlayer(b);
    if (player || !b.linked)
        return player;
    const char* name = std::getenv("BF2_BLOOD_BRIDGE_NAME");
    b.yawOwed = b.pitchOwed = 0.0f;
    b.weaponSlot = 0;
    return join(b, std::string(name && *name ? name : "Player").substr(0, 27));
}

void choose(Bridge& b, world::IPlayer* player)
{
    const std::uint32_t tapped = b.tapped;
    b.tapped = 0;
    if (tapped & kButtonGiveUp && player->getIsAlive())
    {
        world::IObject* const none = nullptr;
        python::PyRef args = python::buildArgs(player, player, none, none, none);
        python::pythonHost()->handleEvent(static_cast<ScriptEvent>(1), args.get());
        gameLogic->killPlayer(player, true, true);
    }
    if (player->getIsAlive() && !player->getIsManDown())
        return;
    if (tapped & kButtonSwitchTeam)
    {
        gameLogic->selectTeam(player, player->getTeam() == 1 ? 2 : 1);
        gameLogic->selectSpawnGroup(player, 0);
        return;
    }
    if (b.input.kit != kNoKit && b.input.kit != player->getKit() &&
        !gameLogic->getKitTemplateString(player->getTeam(), b.input.kit).empty())
        gameLogic->selectKitAndUnlockLevel(player, b.input.kit, 0);
    if (b.input.spawnPoint && b.input.spawnPoint != player->getSpawnGroup())
        gameLogic->selectSpawnGroup(player, b.input.spawnPoint);
}

void set(io::PlayerInput& input, io::PlayerInputMap id, float value)
{
    input.inputs[id] = value;
    input.setInputIsMapped(id, true);
}

// Turns the degrees still owed into one tick's mouse movement. The engine keeps a mouse axis in
// steps of 0.01, cut toward zero, so the part it would lose stays owed.
float mouse(float& owedDegrees, float degreesPerUnit)
{
    // Two finite totals can still be an infinite distance apart.
    if (!(degreesPerUnit > 0.0f) || !std::isfinite(owedDegrees))
    {
        owedDegrees = 0.0f;
        return 0.0f;
    }
    float steps = std::trunc(owedDegrees / degreesPerUnit * 100.0f);
    if (steps > 32000.0f) steps = 32000.0f;
    if (steps < -32000.0f) steps = -32000.0f;
    if (steps == 0.0f)
        return 0.0f;
    owedDegrees -= steps * 0.01f * degreesPerUnit;
    return (steps + (steps > 0.0f ? 0.25f : -0.25f)) * 0.01f;
}

void queueInput(Bridge& b, world::IPlayer* player, int ticks)
{
    ActionBuffer* const buffer = player->getActionBuffer();
    // The server takes one action a tick. More than a few waiting means it is not simulating, and
    // they would all be played late.
    if (buffer->size() > 4)
        return;

    io::PlayerInput input;
    std::memset(input.inputs, 0, sizeof input.inputs);
    input.mappingFlags = 0;
    input.dword0 = input.dword1 = 0;
    input.flag = 0;

    const unsigned int age = static_cast<unsigned int>(WorldPref::getTickCount()) - b.inputTick;
    const bool fresh = b.haveInput && age <= kInputLifetimeTicks;
    const std::uint32_t buttons = fresh ? b.pressed | b.input.buttons : 0;
    b.pressed = 0;

    set(input, io::PIThrottle, fresh ? std::fmax(-1.0f, std::fmin(1.0f, b.input.forward)) : 0.0f);
    set(input, io::PIYaw, fresh ? std::fmax(-1.0f, std::fmin(1.0f, b.input.sideways)) : 0.0f);

    static const struct { std::uint32_t button; io::PlayerInputMap input; } kButtons[] = {
        { kButtonFire, io::PIFire },     { kButtonAltFire, io::PIAltFire }, { kButtonJump, io::PIAction },
        { kButtonCrouch, io::PICrouch }, { kButtonProne, io::PILie },       { kButtonSprint, io::PISprint },
        { kButtonReload, io::PIReload }, { kButtonUse, io::PIUse },         { kButtonDrop, io::PIDrop },
    };
    for (const auto& entry : kButtons)
        set(input, entry.input, buttons & entry.button ? 1.0f : 0.0f);

    const std::uint8_t slot = fresh ? b.input.weaponSlot : 0;
    for (int i = 0; i < 9; ++i)
        set(input, static_cast<io::PlayerInputMap>(io::PIWeaponSelect1 + i),
            slot == i + 1 && slot != b.weaponSlot ? 1.0f : 0.0f);
    if (fresh)
        b.weaponSlot = slot;

    const bool alive = player->getIsAlive() && !player->getIsManDown();
    if (!alive || !b.wasAlive)
        b.yawOwed = b.pitchOwed = 0.0f;
    if (alive && !b.wasAlive)
        b.weaponSlot = 0;
    b.wasAlive = alive;

    float speed = 1.0f;
    world::IObject* vehicle = player->getVehicle();
    if (alive && vehicle && vehicle->getTemplate()->getClassID() == world::CID_SoldierTemplate && player->getCamera())
        speed = static_cast<world::Soldier*>(vehicle)->getMouseSpeedMod();
    static const float* const factorX = Vars::getFloat("phy-soldier-look-factor-x", 5.0f);
    static const float* const factorY = Vars::getFloat("phy-soldier-look-factor-y", 5.0f);

    // GameServer::update takes one step when it is more than ten behind.
    for (int i = 0; i < (ticks > 10 ? 1 : ticks); ++i)
    {
        set(input, io::PIMouseLookX, i ? 0.0f : mouse(b.yawOwed, *factorX * speed));
        set(input, io::PIMouseLookY, i ? 0.0f : mouse(b.pitchOwed, *factorY * speed));
        PlayerAction action;
        action.set(input);
        action.m_inputIndex = static_cast<int>(WorldPref::getTickCount());
        buffer->pushBack(action);
    }
}

} // namespace

Step::Step(int ticks)
{
    Bridge* b = bridge();
    if (!b || !inGame())
        return;
    receive(*b);
    world::IPlayer* player = joinedPlayer(*b);
    if (!player)
        return;
    if (b->haveInput)
        choose(*b, player);
    queueInput(*b, player, ticks);
    Watch::begin();
}

Step::~Step()
{
    Watch::end();
    Bridge* b = bridge();
    // The step can end the round's level, so the game is looked at again.
    if (!b || !inGame())
        return;
    logSoldiers(*b);
    if (!b->linked)
        return;
    const unsigned int tick = static_cast<unsigned int>(WorldPref::getTickCount());
    if (b->flagsSent.empty() || tick - b->tablesTick >= kTableIntervalTicks)
    {
        listenForKills();
        sendTables(*b);
        b->tablesTick = tick;
    }
    sendState(*b);
    sendImpacts(*b);
    sendEvents(*b);
}

} // namespace bloodbridge
