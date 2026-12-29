// Plays server messages to the game's own GhostManager, NetworkManager, SoldierNetworkable, SimpleObjectNetworkable
// and KitNetworkable, and lets GameClient guess between them. After every step it prints the calls they made, every
// record they keep and every field they set. checks/programs/check_receive plays the same script in Blood and must
// print the same.
//
// Usage: receive make <seed> <scenarios>   writes a script; the messages in it are written by the C++ classes too
//        receive play <script>
//
// The objects are those of objects.cpp. Soldiers, parachutes and supply drops are bundles in memory large enough for
// the fields of the class that the readers take them for, with the few methods the readers call put into their table.
#define main objects_main
#include "objects.cpp"
#undef main

#include <csetjmp>
#include <random>

#include "Animation/BoneAnimation/RagDoll.h"
#include "Core/System.h"
#include "Game/Common/GhostManager.h"
#include "Game/GameClient/GameClient.h"
#include "Game/IGame.h"
#include "Game/IGameClient.h"
#include "Game/Objects/Game/Ladder.h"
#include "Game/Objects/Game/Parachute.h"
#include "Game/Objects/Game/Soldier.h"
#include "Game/Objects/Game/SoldierTemplate.h"
#include "Game/Objects/Game/SupplyObject.h"
#include "Game/Objects/Game/Zipline.h"
#include "Game/Objects/IItemObject.h"
#include "Game/Objects/IWeaponObject.h"
#include "Game/Objects/Networkables/Networkables.h"
#include "Game/Objects/RotationalBundleTemplate.h"
#include "IO/BitStream.h"
#include "IO/Network/NetworkStats.h"
#include "Physics/SoldierResponse.h"

namespace dice { namespace hfe { namespace WorldPref { extern double mWorldTime; } } }

// Some records leave bytes unset until a message sets them; they are compared, so all memory starts as zeros.
void* operator new(size_t n) { return calloc(1, n ? n : 1); }
void* operator new[](size_t n) { return calloc(1, n ? n : 1); }
void operator delete(void* p) noexcept { free(p); }
void operator delete[](void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }
void operator delete[](void* p, size_t) noexcept { free(p); }

// What the systems around the readers keep.

struct Node { Vec3 vectors[8]; int sleepiness; };
struct Armour { float most, wreck, points; };
struct Crew { int player; IObject* soldier; IObject* kit; vector<IObject*> weapons[3]; vector<IObject*> all; IObject* held[3]; };
struct Extras { float stamina, ability; bool sprints; int ammo; };
static std::map<uint64_t, Node> nodes;
static std::map<uint64_t, Armour> armours;
static std::map<const IObject*, Crew> crews;
static std::map<const IObject*, Extras> extras;
static std::map<const IObject*, int> items;
static IObject* own_vehicle;
static IObject* own_body;
static int seen_move;
static unsigned own_control;
static GhostManager* ghosts;

static Crew& crew(const IObject* o)
{
    if (!crews.count(o)) crews[o].player = -1;
    return crews[o];
}
static world::IPlayer* player_on(const IObject* o)
{
    const int n = crew(o).player;
    return n < 0 ? 0 : playerManager->getPlayerFromId(n);
}

static const char* const vector_names[] = {"speed", "push", "drag", "spin", "spin push", "spin drag", "local speed", "local spin"};
template <int I> static const Vec3* get_vector(StandIn* s) { return &nodes[s->number].vectors[I]; }
template <int I> static void set_vector(StandIn* s, const Vec3& v)
{
    nodes[s->number].vectors[I] = v;
    note(text("node %s %u %u %u ", vector_names[I], bits(v.x), bits(v.y), bits(v.z)), s->number);
}

struct Kind
{
    string name; unsigned id; int items; bool node, mobile, response, armour; float most, wreck; char net;
    io::NetworkableInfo* info;
};
static std::map<const IObjectTemplate*, Kind> kinds;

// The tables of objects.cpp, each with what is changed below: those fill themselves again at every call.
static Table& own_node_table() { static Table t = node_table(); return t; }
static Table& own_armour_table() { static Table t = armour_table(); return t; }
static Table& own_seats_table() { static Table t = seats_table(); return t; }
static Table& own_person_table() { static Table t = person_table(); return t; }

static void fill_tables()
{
    own_node_table()
        .on(&IPhysicsNode::getIsMobile, +[](StandIn* s) { return s->object && kinds[s->object->getTemplate()].mobile; })
        .on(&IPhysicsNode::getPositionalSpeed, &get_vector<0>).on(&IPhysicsNode::setPositionalSpeed, &set_vector<0>)
        .on(&IPhysicsNode::getPositionalAcceleration, &get_vector<1>).on(&IPhysicsNode::setPositionalAcceleration, &set_vector<1>)
        .on(&IPhysicsNode::getPositionalFriction, &get_vector<2>).on(&IPhysicsNode::setPositionalFriction, &set_vector<2>)
        .on(&IPhysicsNode::getRotationalSpeed, &get_vector<3>).on(&IPhysicsNode::setRotationalSpeed, &set_vector<3>)
        .on(&IPhysicsNode::getRotationalAcceleration, &get_vector<4>).on(&IPhysicsNode::setRotationalAcceleration, &set_vector<4>)
        .on(&IPhysicsNode::getRotationalFriction, &get_vector<5>).on(&IPhysicsNode::setRotationalFriction, &set_vector<5>)
        .on(&IPhysicsNode::getLocalLinearSpeed, &get_vector<6>).on(&IPhysicsNode::setLocalLinearSpeed, &set_vector<6>)
        .on(&IPhysicsNode::getLocalAngularSpeed, &get_vector<7>).on(&IPhysicsNode::setLocalAngularSpeed, &set_vector<7>)
        .on(&IPhysicsNode::getIsSleeping, +[](StandIn* s) { return nodes[s->number].sleepiness == -1; })
        .on(&IPhysicsNode::getSleepiness, +[](StandIn* s) { return nodes[s->number].sleepiness; })
        .on(&IPhysicsNode::setSleepiness, +[](StandIn* s, int v) {
            nodes[s->number].sleepiness = v;
            note(text("node sleepiness %d ", v), s->number);
        })
        .on(&IPhysicsNode::setIsAwake, +[](StandIn* s) { nodes[s->number].sleepiness = 0; note("node awake ", s->number); })
        .on(&IPhysicsNode::setPrevTransformation, +[](StandIn* s, const Mat4&) { note("node last place ", s->number); });
    own_armour_table()
        .on(&IArmorGLComp::getMaxHitPoints, +[](StandIn* s) { return armours[s->number].most; })
        .on(&IArmorGLComp::getMaxWreckHitPoints, +[](StandIn* s) { return armours[s->number].wreck; })
        .on(&IArmorGLComp::getHitPoints, +[](StandIn* s) { return armours[s->number].points; })
        .on(&IArmorGLComp::setHitPoints, +[](StandIn* s, float v) {
            armours[s->number].points = v;
            note(text("armour points %u ", bits(v)), s->number);
        })
        .on(&IArmorGLComp::setLastDamageType, +[](StandIn* s, int v) { note(text("armour damage %d ", v), s->number); });
    own_seats_table()
        .on(&IPlayerControlObject::getActiveWeapon, +[](StandIn* s, int slot) { return crew(s->object).held[slot]; })
        .on(static_cast<void* (IPlayerControlObject::*)(int)>(&IPlayerControlObject::getWeapons),
            +[](StandIn* s, int slot) { return &crew(s->object).weapons[slot]; })
        .on(&IPlayerControlObject::setActiveWeapon, +[](StandIn* s, IObject* weapon, int slot) {
            crew(s->object).held[slot] = weapon;
            note(text("hold %u in %d ", number_of(weapon), slot), number_of(s->object));
        })
        .on(&IPlayerControlObject::setAmmoStatus, +[](StandIn* s, int v) { note(text("ammo %d ", v), number_of(s->object)); })
        .on(&IPlayerControlObject::setIsDucking, +[](StandIn* s, bool v) { note(text("ducks %d ", v), number_of(s->object)); })
        .on(&IPlayerControlObject::setSprintStamina, +[](StandIn* s, float v) { extras[s->object].stamina = v; })
        .on(&IPlayerControlObject::setIsSprinting, +[](StandIn* s, bool v) { extras[s->object].sprints = v; })
        .on(&IPlayerControlObject::onFirstGhost, +[](StandIn* s) { note("first ghost 0 ", number_of(s->object)); })
        .on(&IPlayerControlObject::getOwnCameras, +[](StandIn*) { static std::map<int, ICameraObject*> none; return &none; })
        .on(&IPlayerControlObject::isChildSoldierActive, +[](StandIn* s) { return crew(s->object).soldier != 0; })
        .on(&IPlayerControlObject::getOccupingObject, +[](StandIn* s) { return crew(s->object).soldier; });
    own_person_table()
        .on(&world::IPlayer::getVehicle, +[](Person*) { return own_vehicle; })
        .on(&world::IPlayer::getDefaultVehicle, +[](Person*) { return own_body; })
        // Player::setStateSync, whose content is not read yet: the length before it is read once more and passed over.
        .on(&world::IPlayer::setStateSync, +[](Person*, io::BitStream* s, IObject* o, double) {
            io::BSPosition length;
            length.m_readWriteSwitch = 1;
            length.m_position = s->getBitPosition() - 10;
            s->setPosition(length);
            unsigned left = 0;
            s->readBits(&left, 10);
            s->skipBits(left);
            note("player state passed over 0 ", number_of(o));
            if (!s->m_error) return true;
            s->clearError();
            return false;
        });
}

static Table& item_table()
{
    static Table t;
    t.on(&IItemObject::getItemIndex, +[](StandIn* s) { return items[s->object]; });
    return t;
}
static Table& in_hands_table()
{
    static Table t;
    t.on(&IItemObject::enableItem, +[](StandIn* s) { note(text("item on %d ", static_cast<Soldier*>(s->object)->m_activeItemIndex), number_of(s->object)); return true; })
        .on(&IItemObject::disableItem, +[](StandIn* s) { note(text("item off %d ", static_cast<Soldier*>(s->object)->m_activeItemIndex), number_of(s->object)); });
    return t;
}
static Table& carried_table()
{
    static Table t;
    t.on(&IObject::queryInterface, +[](StandIn* s, unsigned) { return stand_in(in_hands_table(), 0, s->object); });
    return t;
}
static Table& weapon_table()
{
    static Table t;
    t.on(&IWeaponObject::setZoom, +[](StandIn* s, int v) { note(text("weapon zoom %d ", v), number_of(s->object)); })
        .on(&IWeaponObject::setWeaponState, +[](StandIn* s, unsigned v) { note(text("weapon state %u ", v), number_of(s->object)); });
    return t;
}
// What a soldier answers through the interface that is not its first.
static Table& soldier_face()
{
    static Table t;
    t.on(&ISoldier::getOccupingPlayer, +[](ISoldier* s) { return player_on(static_cast<Soldier*>(s)); })
        .on(&ISoldier::getKit, +[](ISoldier* s) { return crew(static_cast<Soldier*>(s)).kit; });
    return t;
}

static bool is_seat(unsigned id)
{
    return id == CID_PlayerControlObjectTemplate || id == CID_SoldierTemplate || id == CID_ParachuteTemplate
        || id == CID_FreeCameraTemplate || id == CID_LadderContainerTemplate || id == CID_ZiplineContainerTemplate
        || id == CID_GrapplingHookRopeContainerTemplate;
}

struct Slots
{
    void* slots[700];
    // The table of `object` up to the first method that only the class it is taken for has.
    Slots(void* object, size_t known)
    {
        for (void*& s : slots) s = reinterpret_cast<void*>(&nothing);
        memcpy(slots, *static_cast<void***>(object) - 2, (known + 2) * sizeof(void*));
    }
    template <class M, class F> Slots& on(M method, F* function)
    {
        slots[slot(method) + 2] = reinterpret_cast<void*>(function);
        return *this;
    }
};
static void** soldier_slots(void* object)
{
    static Slots t(object, slot(&Soldier::getOccupingPlayer));
    t.on(&Soldier::getOccupingPlayer, +[](Soldier* s) { return player_on(s); })
        .on(&Soldier::isOccupied, +[](Soldier* s) { return player_on(s) != 0; })
        .on(static_cast<void* (Soldier::*)()>(&Soldier::getWeapons), +[](Soldier* s) { return &crew(s).all; })
        .on(&Soldier::getItem, +[](Soldier* s, int) { return stand_in(carried_table(), 0, s); })
        .on(&Soldier::enableItem, +[](Soldier* s, char item) {
            s->m_activeItemIndex = item;
            note(text("item in hands %d ", item), number_of(s));
            return true;
        })
        .on(&Soldier::setAmmoStatus, +[](Soldier* s, int v) { extras[s].ammo = v; })
        .on(&Soldier::setCurrentAbility, +[](Soldier* s, float v) { extras[s].ability = v; })
        .on(&Soldier::getLadderId, +[](Soldier* s) { return s->m_ladderId; })
        .on(&Soldier::setLadderId, +[](Soldier* s, unsigned n) { s->m_ladderId = n; })
        .on(&Soldier::getZiplineId, +[](Soldier* s) { return s->m_ziplineId; })
        .on(&Soldier::setZiplineId, +[](Soldier* s, unsigned n) { s->m_ziplineId = n; });
    return t.slots + 2;
}
static void** parachute_slots(void* object)
{
    static Slots t(object, slot(&Parachute::setTriggerMessage));
    t.on(&Parachute::setTriggerMessage, +[](Parachute* p, int v) { note(text("parachute trigger %d ", v), number_of(p)); });
    return t.slots + 2;
}

template <class Base> struct Own : Tested<Base>
{
    template <class T> explicit Own(const T* t) : Tested<Base>(t)
    {
        const unsigned id = t->getClassID();
        IObject* const self = this;
        if (id == CID_SoldierTemplate)
        {
            Soldier* const s = static_cast<Soldier*>(self);
            *reinterpret_cast<void***>(static_cast<ISoldier*>(s)) = soldier_face().slots;
            s->m_activeItemIndex = -1;
            *reinterpret_cast<void***>(self) = soldier_slots(self);
        }
        if (id == CID_ParachuteTemplate) *reinterpret_cast<void***>(self) = parachute_slots(self);
    }
    static void* operator new(size_t n) { return calloc(1, n + sizeof(Soldier) + sizeof(Parachute) + sizeof(SupplyObject)); }
    static void operator delete(void*) {}
    void* queryInterface(unsigned iid) const
    {
        const unsigned id = this->getTemplate()->getClassID();
        IObject* const self = const_cast<Own*>(this);
        if (iid == IID_ISoldier) return id == CID_SoldierTemplate ? static_cast<ISoldier*>(static_cast<Soldier*>(self)) : 0;
        if (iid == IID_IPlayerControlObject) return is_seat(id) ? stand_in(own_seats_table(), 0, self) : 0;
        if (iid == IID_IItemObject) return items.count(self) ? stand_in(item_table(), 0, self) : 0;
        if (iid == IID_IWeaponObject) return items.count(self) ? stand_in(weapon_table(), 0, self) : 0;
        return Base::queryInterface(iid);
    }
};
template <class Base, class Made> struct OwnTemplate : TestedTemplate<Base, Made>
{
    static void* operator new(size_t n) { return calloc(1, n + sizeof(SoldierTemplate)); }
    IObject* createObject() const { return new Own<Made>(this); }
    void setPhysicsNodeComponent(IObject* o) const
    {
        if (this->extra.node) o->setComponent(IID_IPhysicsNode, as<IBase>(stand_in(own_node_table(), 1000 + o->getObjectId(), o)));
    }
    void setResponsePhysicsComponent(IObject* o) const
    {
        if (!this->extra.response) return;
        StandIn* s = static_cast<StandIn*>(calloc(1, sizeof(SoldierResponsePhysics) + sizeof(StandIn)));
        s->table = response_table().slots;
        s->number = 2000 + o->getObjectId();
        o->setComponent(IID_IResponsePhysics, as<IBase>(s));
    }
};

// The parts of other classes that the readers call directly.
namespace dice { namespace hfe {
Flag32Bits<world::IPlayer> g_playerFlagBit3(3);
namespace world {
std::map<int, Ladder*> ladderMap;
std::map<int, Zipline*> ziplineMap;
template <class T> static int key_of(const std::map<int, T*>& m, T* value)
{
    for (const auto& e : m) if (e.second == value) return e.first;
    return 0;
}
static Soldier* who(ISoldier* s) { return static_cast<Soldier*>(s); }
void Ladder::attachSoldier(ISoldier* s)
{
    if (!key_of(ladderMap, this)) return;
    note(text("ladder taken %d ", key_of(ladderMap, this)), number_of(who(s)));
    if (player_on(who(s))) who(s)->m_ladderId = key_of(ladderMap, this);
}
void Ladder::detachSoldier(ISoldier* s)
{
    if (!key_of(ladderMap, this)) return;
    note(text("ladder left %d ", key_of(ladderMap, this)), number_of(who(s)));
    who(s)->m_ladderId = 0;
}
void Ladder::setCurrentState(ISoldier* s, float at)
{
    if (key_of(ladderMap, this)) note(text("ladder %d at %u ", key_of(ladderMap, this), bits(at)), number_of(who(s)));
}
void Zipline::attachSoldier(ISoldier* s)
{
    if (!key_of(ziplineMap, this)) return;
    note(text("zipline taken %d ", key_of(ziplineMap, this)), number_of(who(s)));
    if (player_on(who(s))) who(s)->m_ziplineId = key_of(ziplineMap, this);
}
bool Zipline::detachSoldier(ISoldier* s)
{
    if (!key_of(ziplineMap, this)) return false;
    note(text("zipline left %d ", key_of(ziplineMap, this)), number_of(who(s)));
    who(s)->m_ziplineId = 0;
    return true;
}
void Zipline::setCurrentState(ISoldier* s, float at)
{
    if (key_of(ziplineMap, this)) note(text("zipline %d at %u ", key_of(ziplineMap, this), bits(at)), number_of(who(s)));
}
void Soldier::updateTransformation() {}
void Soldier::updateCameraTransformation() { note("soldier parts placed 0 ", number_of(this)); }
void Soldier::setIsSkyDiving(bool v) { m_isSkyDiving = v; }
void SupplyObject::setSuppliesLanded(bool v) { m_suppliesLanded = v; }
}
} }
// The totals of the network graph, which nothing here reads.
io::RegistredNetworkStats::RegistredNetworkStats(const string& name, const Vec3& colour) : m_name(name), m_writeBits(0), m_readBits(0), m_colour(colour) {}
void dice::anim::RagDoll::skipCurrentState(io::BitStream* s)
{
    unsigned length = 0;
    s->readBits(&length, 9);
    s->skipBits(length);
}
void dice::anim::RagDoll::readCurrentState(io::BitStream* s)
{
    skipCurrentState(s);
    for (const auto& o : objectManager->m_allRegisteredObjects)
        if (kinds[o.second->getTemplate()].id == CID_SoldierTemplate && static_cast<Soldier*>(o.second)->m_ragDoll == this)
            note("fallen body passed over 0 ", o.first);
}

static IObject* find(const string& number_or_none)
{
    if (number_or_none == "-") return 0;
    const auto it = objectManager->m_allRegisteredObjects.find(flag_word(number_or_none));
    return it == objectManager->m_allRegisteredObjects.end() ? 0 : it->second;
}
static void walk(IObject* o, vector<IObject*>& all)
{
    all.push_back(o);
    for (IObject* c = o->getChild(); c; c = c->getSibling()) walk(c, all);
}
static bool is_soldier(const IObject* o) { return kinds[o->getTemplate()].id == CID_SoldierTemplate; }

static io::INetworkable* make_networkable(char kind)
{
    if (kind == 'S') return new SoldierNetworkable;
    if (kind == 'O') return new SimpleObjectNetworkable;
    return new KitNetworkable;
}

// Playing one step.

static jmp_buf after_abort;
static void aborted(int) { siglongjmp(after_abort, 1); }
static string hex(const unsigned char* b, size_t n)
{
    string s;
    for (size_t i = 0; i < n; ++i) s += text("%02x", b[i]);
    return s;
}

static void declare_kind(const Words& w)
{
    Kind k = {w[1], unsigned(number(w[2])), number(w[4]), w[5] == "1", w[6] == "1", w[7] == "1", w[8] != "-", 0, 0, w[10][0], new io::NetworkableInfo};
    if (k.armour) { k.most = from_bits(w[8]); k.wreck = from_bits(w[9]); }
    k.info->setBasePriority(from_bits(w[11]));
    k.info->setPredictionMode(w[12] == "linear" ? io::PMLinear : w[12] == "off" ? io::PMCubic : io::PMNone);
    k.info->setIsUnique(w[13] == "1");
    k.info->setForceNetworkableId(w[14] == "1");
    const Extra extra = {k.id, k.node, k.response, 0, false};
    ObjectTemplate* t;
    if (w[3] == "S") { auto* p = new OwnTemplate<SimpleObjectTemplate, SimpleObject>; p->extra = extra; t = p; }
    else if (w[3] == "T")
    {
        auto* p = new OwnTemplate<RotationalBundleTemplate, Bundle>;
        p->extra = extra;
        p->m_automaticReset = w[16] == "1";
        p->m_inputToYaw = io::PlayerInputMap(number(w[17]));
        p->m_inputToPitch = io::PlayerInputMap(number(w[18]));
        p->m_inputToRoll = io::PlayerInputMap(number(w[19]));
        p->m_maxRotation = vec_at(w, 20);
        p->m_minRotation = vec_at(w, 23);
        p->m_maxSpeed = vec_at(w, 26);
        p->m_acceleration = vec_at(w, 29);
        t = p;
    }
    else
    {
        auto* p = new OwnTemplate<BundleTemplate, Bundle>;
        p->extra = extra;
        SoldierTemplate* const s = static_cast<SoldierTemplate*>(static_cast<BundleTemplate*>(p));
        if (reinterpret_cast<char*>(&s->m_inventorySize) < reinterpret_cast<char*>(p) + sizeof *p) abort();
        s->m_inventorySize = k.items;
        t = p;
    }
    t->m_templateName = k.name;
    templates.push_back(t);
    t->m_templateId = templates.size();
    kinds[t] = k;
}

static bool play(const string& line)
{
    const Words w = split(line, ' ');
    const string& op = w[0];
    if (op == "new")
    {
        kinds.clear();
        // A scenario that ended while an object waited in the pool: the C++ stops when it has to delete such an object.
        if (objectManager) for (const auto& o : objectManager->m_allRegisteredObjects) if (o.second) o.second->updateFlags(0, 0x20);
        start_again();
        nodes.clear(); armours.clear(); crews.clear(); extras.clear(); items.clear();
        own_vehicle = own_body = 0;
        seen_move = -1;
        own_control = 0;
        ladderMap.clear(); ziplineMap.clear();
        dice::hfe::WorldPref::mWorldTime = 0;
        io::networkManager = network;
        ghosts = new GhostManager(GhostManagerMode(w[1] == "recording"), 1000);
        static Person observer;
        observer.table = own_person_table().slots;
        ghosts->m_player = reinterpret_cast<world::IPlayer*>(&observer);
        return true;
    }
    if (op == "kind") { declare_kind(w); return true; }
    if (op == "entry") { declare(w); return true; }
    if (op == "ways")
    {
        for (int n = 1; n <= number(w[1]); ++n) ladderMap[n] = static_cast<Ladder*>(calloc(1, 8));
        for (int n = 1; n <= number(w[2]); ++n) ziplineMap[n] = static_cast<Zipline*>(calloc(1, 8));
        return true;
    }
    if (op == "person")
    {
        const int n = number(w[1]);
        if (!playerManager->getPlayerFromId(n)) playerManager->createPlayer(0, "p" + w[1], n);
        Person* const p = reinterpret_cast<Person*>(playerManager->getPlayerFromId(n));
        p->table = own_person_table().slots;
        p->remote = w[2] == "1";
        return true;
    }
    if (op == "local")
    {
        playerManager->setLocalHumanPlayer(w[1] == "-" ? 0 : playerManager->getPlayerFromId(number(w[1])));
        own_vehicle = w[1] == "-" ? 0 : find(w[2]);
        own_body = w[1] == "-" ? 0 : find(w[3]);
        return true;
    }
    if (op == "times")
    {
        network->m_interpolationTime = number(w[1]);
        network->m_extrapolationTime = number(w[2]);
        network->m_globalPredictionMode = number(w[3]);
        return true;
    }
    if (op == "spawn")
    {
        ObjectTemplate* const t = templates[number(w[1])];
        const Mat4 place = mat_at(w, 3);
        IObject* const root = objectManager->createObject(t, 0, &place);
        vector<IObject*> all;
        walk(root, all);
        for (IObject* o : all)
        {
            const Kind& k = kinds[o->getTemplate()];
            if (k.armour)
            {
                const uint64_t n = 3000 + o->getObjectId();
                armours[n].most = k.most;
                armours[n].wreck = k.wreck;
                o->setComponent(IID_IArmorGLComp, as<IBase>(stand_in(own_armour_table(), n)));
            }
            if (k.net == '-') continue;
            io::INetworkable* const n = make_networkable(k.net);
            n->setNetworkableInfo(k.info);
            n->init(o);
            n->m_isInNetwork = false;
            o->setComponent(io::IID_INetworkable, n);
        }
        note("= known as ", network->addObject(root, flag_word(w[2])));
        return true;
    }
    if (op == "guess") { dice::hfe::WorldPref::mWorldTime = number(w[1]) / 1000.0; static_cast<GameClient*>(0)->predictRemoteObjects(0); return true; }
    if (op == "message")
    {
        vector<unsigned char> bytes;
        for (size_t i = 0; w.size() > 1 && i + 1 < w[1].size(); i += 2) bytes.push_back(strtoul(w[1].substr(i, 2).c_str(), 0, 16));
        io::BitStream s(bytes.size());
        s.setData(bytes.data(), bytes.size());
        s.setReadMode();
        note("= read ", ghosts->processReceivedPacket(&s));
        return true;
    }

    IObject* const o = find(w[1]);
    if (!o) { out.push_back("skip"); return true; }
    if (op == "gone")
    {
        if (o->getNetworkable()) network->removeNetworkable(o->getNetworkable()->m_networkableId);
        objectManager->destroyObject(o);
        objectManager->destroyObjects();
        return true;
    }
    if (op == "crew")
    {
        crew(o).player = number(w[2]);
        crew(o).soldier = find(w[3]);
        crew(o).kit = find(w[4]);
        return true;
    }
    if (op == "guns")
    {
        Crew& c = crew(o);
        const int slot = number(w[2]);
        c.weapons[slot].clear();
        for (size_t i = 3; i + 1 < w.size(); i += 2) { c.weapons[slot].push_back(find(w[i])); items[find(w[i])] = number(w[i + 1]); }
        c.all.clear();
        for (const auto& v : c.weapons) c.all.insert(c.all.end(), v.begin(), v.end());
        return true;
    }
    if (op == "untold") { if (o->getNetworkable()) network->removeNetworkable(o->getNetworkable()->m_networkableId); return true; }
    if (op == "told") { note("= known as ", network->addObject(o, flag_word(w[2]))); return true; }
    if (op == "pooled") { o->updateFlags(w[2] == "1" ? 0x20 : 0, w[2] == "1" ? 0 : 0x20); return true; }
    if (op == "stick") { o->addChild(find(w[2])); return true; }
    if (op == "free") { o->getParent()->removeChild(o); return true; }
    if (op == "fall") { static_cast<Soldier*>(o)->m_ragDoll = w[2] == "1" ? static_cast<dice::anim::RagDoll*>(calloc(1, sizeof(dice::anim::RagDoll))) : 0; return true; }
    if (op == "node")
    {
        Node& n = nodes[1000 + o->getObjectId()];
        n.vectors[number(w[2])] = vec_at(w, 3);
        n.sleepiness = number(w[6]);
        return true;
    }
    if (op == "points") { armours[3000 + o->getObjectId()].points = from_bits(w[2]); return true; }
    io::INetworkable* const n = o->getNetworkable();
    if (!n) { out.push_back("skip"); return true; }
    if (op == "again") { n->reset(); return true; }
    if (op == "owner") { n->m_networkableObject->setOwnerID(number(w[2])); return true; }
    if (op == "ours") { n->m_isInNetwork = w[2] == "1"; return true; }
    if (op == "single")
    {
        static_cast<io::NetworkableObjectBase*>(n->m_networkableObject)->m_dword0C = number(w[3]);
        n->m_networkableObject->predict(from_bits(w[2]));
        return true;
    }
    return false;
}

static void show_floats(string& s, std::initializer_list<float> values) { for (float f : values) s += text(" %u", bits(f)); }
static void show_vectors(string& s, std::initializer_list<Vec3> values) { for (const Vec3& v : values) show_floats(s, {v.x, v.y, v.z}); }
static void show_numbers(string& s, std::initializer_list<int> values) { for (int n : values) s += text(" %d", n); }

static void print_state()
{
    string s = text("M %u %lu %u %d %d %u", ghosts->m_tickCount, bits(ghosts->m_timeSeconds), ghosts->m_readBits, ghosts->m_error, seen_move, own_control);
    s += " active=";
    for (const auto& e : network->m_activeDescriptors) s += text("%u,", e.first);
    out.push_back(s);
    s = "D";
    for (const auto& e : network->m_descriptors)
    {
        s += text(" %u=", e.first);
        for (const auto& p : e.second->properties)
        {
            for (io::INetworkable* n : p.networkables) s += text("%u,", number_of(n->m_networkableObject->m_object));
            s += "|";
        }
    }
    out.push_back(s);
    for (const auto& e : objectManager->m_allRegisteredObjects)
    {
        IObject* const o = e.second;
        io::INetworkable* const n = o->getNetworkable();
        if (!n) continue;
        const char kind = kinds[o->getTemplate()].net;
        const auto* const b = static_cast<io::NetworkableObjectBase*>(n->m_networkableObject);
        s = text("O %u %u net=%u", e.first, flags_of(o), n->m_networkableId);
        s += " at=" + show(o->getAbsoluteTransformation()) + " in=" + show(o->getRelativeTransformation());
        s += text(" active=%d owner=%d held=%d guessed=%d", n->m_ghostActive, b->m_ownerId, b->m_dword0C & 0xff, b->m_dword10);
        const auto* const ring = static_cast<io::NetworkableBase*>(n);
        s += text(" ring=%d,%d,%d,%d,%d,%d", ring->m_forceFullUpdate, ring->m_count, ring->m_head, ring->m_tail, ring->m_next, ring->m_prev);
        out.push_back(s);
        if (kind == 'S')
        {
            for (int i = 0; i < 4; ++i)
            {
                const auto& r = static_cast<SoldierNetworkable*>(n)->m_updates[i];
                s = "r";
                show_floats(s, {r.time});
                show_vectors(s, {r.absoluteTrans, r.positionalSpeed, r.positionalAcceleration, r.positionalFriction, r.localLinearSpeed});
                show_floats(s, {r.facingDegrees, r.lookLeftRightAngle, r.pendingTurn, r.lookUpDownAngle});
                show_numbers(s, {r.pose, r.requestedPose, r.hitPoints, r.lastDamageType});
                show_floats(s, {r.smoothedForward, r.smoothedStrafe});
                show_numbers(s, {r.itemIndex, r.poseInputLatch});
                show_floats(s, {r.currentAbility, r.sprintStamina});
                show_numbers(s, {r.isSprinting, r.isSkyDiving, r.isSwimming, r.weaponStowed, r.weaponZoom, r.weaponState, int(r.ladderId)});
                show_floats(s, {r.ladderState});
                show_numbers(s, {int(r.ziplineId)});
                show_floats(s, {r.ziplineState});
                show_numbers(s, {r.responseByteFA, r.ammoStatus});
                out.push_back(s);
            }
            const Soldier& now = *static_cast<Soldier*>(o);
            const Extras& x = extras[o];
            const auto* const body = static_cast<SoldierResponsePhysics*>(static_cast<Object*>(o)->m_responsePhysics);
            s = "s";
            show_floats(s, {now.m_facingDegrees, now.m_lookLeftRightAngle, now.m_float214, now.m_lookUpDownAngle});
            show_numbers(s, {int(now.m_pose), int(now.m_requestedPose)});
            show_floats(s, {now.m_smoothedForward, now.m_smoothedStrafe});
            show_numbers(s, {body && body->m_byteFA});
            show_floats(s, {x.stamina});
            show_numbers(s, {x.sprints});
            show_floats(s, {x.ability});
            show_numbers(s, {now.m_isSkyDiving, now.m_isSwimming, now.m_weaponStowed, now.m_activeItemIndex, int(now.m_poseInputLatch), x.ammo,
                             int(now.m_ladderId), int(now.m_ziplineId), now.m_ragDoll != 0});
            out.push_back(s);
        }
        if (kind == 'O')
        {
            for (int i = 0; i < 4; ++i)
            {
                const auto& r = static_cast<SimpleObjectNetworkable*>(n)->m_records[i];
                s = "r";
                show_floats(s, {r.time});
                show_vectors(s, {r.position});
                show_floats(s, {r.rotation.x, r.rotation.y, r.rotation.z, r.rotation.w});
                show_vectors(s, {r.vec38, r.vec44, r.vec50, r.vec5C, r.vec68, r.vec74, r.vec80, r.vec8C});
                show_numbers(s, {r.hitPoints, r.byte9C, r.replicationState, r.weaponIndex[0], r.weaponIndex[1], r.weaponIndex[2],
                                 r.parachuteAC, r.supplyB0, r.pcoB4, r.isDucking});
                out.push_back(s);
            }
            const bool supplies = kinds[o->getTemplate()].id == CID_SupplyObjectTemplate;
            out.push_back(text("s %d %d", static_cast<SimpleObject*>(o)->m_replicationState, supplies && static_cast<SupplyObject*>(o)->m_suppliesLanded));
        }
    }
}

// False once the C++ stopped the game, which ends the scenario. What it called just before that is not compared.
static bool step(const string& line)
{
    if (sigsetjmp(after_abort, 1))
    {
        out.assign(1, "fault");
        return false;
    }
    const string head = "> " + (line.compare(0, 8, "message ") ? line : string("message"));
    if (line.compare(0, 4, "new ")) out.push_back(head);
    if (!play(line)) { fprintf(stderr, "line %d: unknown step %s\n", line_number, line.c_str()); _exit(2); }
    if (!line.compare(0, 4, "new ")) out.assign(1, head);
    if (line.compare(0, 5, "kind ") && line.compare(0, 6, "entry ")) print_state();
    return true;
}

// Making a script. The records come from a generator, their bits from the C++ classes that send them.

static std::mt19937 dice_;
static int below(int n) { return int(dice_() % unsigned(n)); }
static bool one_in(int n) { return below(n) == 0; }
static float real(float low, float high) { return low + (high - low) * (dice_() / 4294967295.0f); }
static float length(float most)
{
    switch (below(8))
    {
    case 0: return 0;
    case 1: return real(-0.0001f, 0.0001f);
    case 2: return real(-0.05f, 0.05f);
    case 3: return real(-1, 1);
    default: return real(-most, most);
    }
}
static Vec3 any_vec(float most) { Vec3 v = {length(most), length(most), length(most)}; return v; }
static Vec3 near(const Vec3& a, float most) { const Vec3 d = any_vec(most), v = {a.x + d.x, a.y + d.y, a.z + d.z}; return v; }
static string words(const Vec3& v) { return text("%u %u %u", bits(v.x), bits(v.y), bits(v.z)); }
static string words(const Mat4& t)
{
    string s;
    for (int k = 0; k < 12; ++k) s += text(k ? " %u" : "%u", bits(t.m[k / 3 * 4 + k % 3]));
    return s;
}
static Mat4 any_place(float most)
{
    Mat4 t = Mat4::getIdentity();
    const float a = one_in(3) ? 0 : real(-3, 3), c = cosf(a), s = sinf(a);
    if (one_in(2)) { t.m[0] = c; t.m[2] = -s; t.m[8] = s; t.m[10] = c; }
    else { t.m[5] = c; t.m[6] = s; t.m[9] = -s; t.m[10] = c; }
    const Vec3 p = any_vec(most);
    t.m[12] = p.x; t.m[13] = p.y; t.m[14] = p.z;
    return t;
}

struct Wire
{
    vector<char> bits;
    void add(io::BitStream& s)
    {
        const unsigned count = s.getWriteBitPosition();
        s.setReadMode();
        for (unsigned i = 0; i < count; ++i) { unsigned b = 0; s.readBits(&b, 1); bits.push_back(b & 1); }
    }
    void put(unsigned v, int n) { io::BitStream s(8); s.writeBits(&v, n); add(s); }
    void put(float f) { put(::bits(f), 32); }
    void add(const Wire& w) { bits.insert(bits.end(), w.bits.begin(), w.bits.end()); }
    string words() const
    {
        io::BitStream s(bits.size() / 8 + 9);
        memset(s.getBuffer(), 0, bits.size() / 8 + 9);
        for (char b : bits) { unsigned v = b; s.writeBits(&v, 1); }
        return hex(s.getBuffer(), (bits.size() + 7) / 8);
    }
};

struct Made { unsigned number; int template_number; bool busy; };
static vector<Made> made;
static vector<string> lines;
static bool alive;

static void say(const string& line)
{
    if (!alive) return;
    lines.push_back(line);
    ++line_number;
    alive = step(line);
    out.clear();
}

static std::map<const IObject*, io::INetworkable*> writers;
static Vec3 last_place;

static unsigned some_bits(unsigned all)
{
    switch (below(5))
    {
    case 0: return all;
    case 1: return dice_() & dice_() & all;
    default: return dice_() & all;
    }
}

static void write_soldier(io::BitStream& s, IObject* o, SoldierNetworkable* n, int precision)
{
    SoldierNetworkable::UPDATE& r = n->m_updates[n->m_head];
    r.absoluteTrans = near(last_place, one_in(4) ? 900 : 20);
    r.positionalSpeed = any_vec(12); r.positionalAcceleration = any_vec(2); r.positionalFriction = any_vec(1); r.localLinearSpeed = any_vec(9);
    r.facingDegrees = length(360); r.lookLeftRightAngle = length(95); r.pendingTurn = length(180); r.lookUpDownAngle = length(90);
    r.pose = below(5); r.requestedPose = below(5); r.hitPoints = below(256); r.lastDamageType = below(2);
    r.smoothedForward = length(51); r.smoothedStrafe = length(10);
    const int most = kinds[o->getTemplate()].items;
    r.itemIndex = below(most + 2) - 1;
    const Crew& c = crew(o);
    if (!c.weapons[0].empty() && !one_in(3)) r.itemIndex = std::min(most, items[c.weapons[0][below(c.weapons[0].size())]]);
    r.poseInputLatch = below(4); r.currentAbility = length(1); r.sprintStamina = real(-0.1f, 1.1f);
    r.isSprinting = below(2); r.isSkyDiving = below(2); r.isSwimming = below(2); r.weaponStowed = below(2);
    r.weaponZoom = below(4); r.weaponState = below(2);
    r.ladderId = one_in(2) ? 0 : 1 + below(4); r.ladderState = real(0, 1);
    r.ziplineId = one_in(2) ? 0 : 1 + below(4); r.ziplineState = real(0, 1);
    r.responseByteFA = below(2); r.ammoStatus = below(16);
    unsigned mask = some_bits(0x1FFFFF & ~0x8000u);
    if (one_in(2)) mask &= ~0x110000u;
    if (!o->getArmorComponent()) mask &= ~0x40u;
    if (one_in(12))
    {
        // A fallen body: the state of its bones is any number of bits after their count.
        unsigned v = 0x8000 | (mask & 0x60);
        s.writeBits(&v, 21);
        if (v & 0x40) { unsigned p = below(256), k = below(2); s.writeBits(&p, 8); s.writeBits(&k, 1); }
        if (v & 0x20) { unsigned p = below(5); s.writeBits(&p, 3); s.writeBits(&p, 3); }
        unsigned count = below(90);
        s.writeBits(&count, 9);
        while (count--) { unsigned b = below(2); s.writeBits(&b, 1); }
        return;
    }
    n->getNetUpdate(s, 0, mask, precision);
}
static void write_simple(io::BitStream& s, IObject* o, SimpleObjectNetworkable* n, int precision, io::BaseLineData* base)
{
    SimpleObjectNetworkable::UPDATE& r = n->m_records[n->m_next];
    r.position = near(last_place, one_in(4) ? 900 : 20);
    if (o->getParent()) r.position = any_vec(3);
    Quat q = {real(-1, 1), real(-1, 1), real(-1, 1), real(-1, 1)};
    if (one_in(4)) { q.x = q.z = 0; }
    const float size = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    q.x /= size; q.y /= size; q.z /= size; q.w /= size;
    if (size > 0.01f) r.rotation = q;
    r.vec38 = any_vec(30); r.vec44 = any_vec(3); r.vec50 = any_vec(1); r.vec5C = any_vec(6);
    r.vec68 = any_vec(3); r.vec74 = any_vec(1); r.vec80 = any_vec(30); r.vec8C = any_vec(6);
    const Kind& k = kinds[o->getTemplate()];
    r.hitPoints = k.armour ? below(int(k.most) + int(k.wreck) + 1) - int(k.wreck) : 0;
    r.byte9C = below(2); r.replicationState = below(4);
    for (int& w : r.weaponIndex) w = below(4) - 1;
    r.parachuteAC = below(8); r.supplyB0 = below(2); r.pcoB4 = below(16); r.isDucking = below(2);
    n->getNetUpdate(s, base, some_bits(0x7FFFF), precision);
}
// What the server sends for one id: each record once, however many objects share it.
static Wire write_state(unsigned net, int precision, const Vec3* origin, io::BaseLineData* base)
{
    Wire w;
    const auto d = network->m_descriptors.find(net);
    if (d == network->m_descriptors.end()) return w;
    for (const auto& p : d->second->properties)
    {
        if (p.networkables.empty()) continue;
        IObject* const o = p.networkables[0]->m_networkableObject->m_object;
        const Kind& k = kinds[o->getTemplate()];
        if (k.net == 'K') continue;
        io::INetworkable*& n = writers[o];
        if (!n) { n = make_networkable(k.net); n->setNetworkableInfo(k.info); n->init(o); }
        io::BitStream s(900);
        if (origin) s.setCompressionVector(*origin);
        if (k.net == 'S') write_soldier(s, o, static_cast<SoldierNetworkable*>(n), precision);
        else write_simple(s, o, static_cast<SimpleObjectNetworkable*>(n), precision, base);
        w.add(s);
    }
    return w;
}

static unsigned net_of(const Made& m)
{
    IObject* const o = find(std::to_string(m.number));
    return o && o->getNetworkable() ? o->getNetworkable()->m_networkableId : 0;
}
static int parts_below(IObject* o)
{
    int n = 0;
    for (IObject* c = o ? o->getChild() : 0; c; c = c->getSibling()) n += 1 + parts_below(c);
    return n;
}
static Wire write_control(const Vec3& origin, unsigned net, unsigned parachute)
{
    Wire w;
    w.put(below(2), 1); w.put(below(4000), 31);
    w.put(origin.x); w.put(origin.y); w.put(origin.z);
    w.put(net, 16);
    w.put(parachute != 0, 1);
    if (parachute) w.put(parachute, 16);
    IObject* const o = network->getObject(net);
    const bool soldier = o && is_soldier(o);
    const bool for_soldier = soldier != one_in(12);
    w.put(for_soldier, 1);
    if (for_soldier)
    {
        IObject* const kit = o ? crew(o).kit : 0;
        const bool with_kit = !one_in(6);
        w.put(with_kit, 1);
        if (with_kit) w.put(kit && !one_in(6) ? unsigned(kit->getNetworkable()->m_networkableId) : below(9), 16);
    }
    const bool goes_on = one_in(2);
    // A vehicle with many parts reads on past its baseline, and past the last one lies memory that is not the reader's.
    const int slot = below(parts_below(o) + parts_below(network->getObject(parachute)) > 13 ? 7 : 8);
    w.put(goes_on, 1); w.put(slot, 3);
    static io::BaseLineData all[8];
    memcpy(all, ghosts->m_baseLineData, sizeof all);
    io::BaseLineData& kept = all[slot];
    kept.m_cursor = 0;
    w.add(write_state(net, io::StatePrecisionFull, &origin, goes_on ? &kept : 0));
    if (parachute) w.add(write_state(parachute, io::StatePrecisionFull, &origin, goes_on ? &kept : 0));
    const int left = below(40);
    w.put(left, 10);
    for (int i = 0; i < left; ++i) w.put(below(2), 1);
    return w;
}

static void message(unsigned tick, bool recording, int damage)
{
    Wire w;
    w.put(1, 1);
    w.put(tick, 32);
    vector<unsigned> chosen;
    const int every = 1 + below(3);
    for (const Made& m : made) if (one_in(every) && net_of(m)) chosen.push_back(net_of(m));
    for (const Made& m : made)
    {
        IObject* const o = find(std::to_string(m.number));
        for (IObject* c = o ? o->getChild() : 0; c; c = c->getSibling())
            if (c->getNetworkable() && network->m_descriptors.count(c->getNetworkable()->m_networkableId) && one_in(2))
                if (std::find(chosen.begin(), chosen.end(), c->getNetworkable()->m_networkableId) == chosen.end())
                    chosen.push_back(c->getNetworkable()->m_networkableId);
    }
    if (one_in(9)) chosen.push_back(900 + below(5));
    w.put(chosen.size(), 8);
    const Vec3 origin = near(last_place, 5);
    unsigned own = 0, chute = 0;
    if (one_in(3) || damage == 4)
    {
        for (const Made& m : made)
        {
            const Kind& k = kinds[templates[m.template_number]];
            if (k.id == CID_ParachuteTemplate && one_in(2)) chute = net_of(m);
            else if ((k.id == CID_SoldierTemplate || k.id == CID_PlayerControlObjectTemplate) && (one_in(2) || damage == 4)) own = net_of(m);
        }
        if (one_in(10)) own = 900;
        const Wire c = write_control(origin, own, chute);
        w.put(1, 1);
        w.put(c.bits.size() + ((damage == 1 || damage == 4) && one_in(3) ? 1 : 0), 12);
        w.add(c);
    }
    else w.put(0, 1);
    for (unsigned net : chosen)
    {
        const int what = one_in(14) ? 3 : one_in(25) ? 0 : 1;
        w.put(damage == 1 && one_in(8) ? 2 : what, 2);
        w.put(net, 16);
        if (what != 1) continue;
        const Wire s = write_state(net, io::StatePrecisionGhost, 0, 0);
        w.put(one_in(8), 1);
        const bool known = network->m_descriptors.count(net);
        const unsigned count = known ? s.bits.size() : below(60);
        w.put(count + (damage == 1 && one_in(6) ? 1 : 0), recording ? 13 : 11);
        w.add(s);
        if (!known) for (unsigned i = 0; i < count; ++i) w.put(below(2), 1);
    }
    if (damage == 2) for (int i = 1 + below(4); i--; ) w.bits[below(w.bits.size())] ^= 1;
    if (damage == 3) w.bits.resize(1 + below(w.bits.size()));
    say("message " + w.words());
}

// How far a turning part goes: often the same, so that parts of different templates share records. The smallest change
// here still counts as the same.
static string some_limits()
{
    const bool usual = one_in(2);
    string s = text(" %d", one_in(4));
    for (int axis = 0; axis < 3; ++axis) s += text(" %d", !usual && one_in(9) ? 7 : axis);
    for (int i = 0; i < 12; ++i) s += text(" %u", bits((i % 3 ? 0 : 30.0f * (i / 3)) + (!usual && one_in(12) ? 0.001f : one_in(9) ? 1e-8f : 0)));
    return s;
}
static void kind_line(const char* name, unsigned id, const char* class_name, char base, char net, int items, bool own_id = one_in(6))
{
    const bool armour = !one_in(3), node = !one_in(6);
    const float most = armour ? float(one_in(3) ? 1 + below(9) : 50 * (1 + below(30))) + (one_in(4) ? 0.5f : 0) : 0;
    const float wreck = one_in(2) ? 0 : float(below(60)) + (one_in(4) ? 0.25f : 0);
    const bool fixed = one_in(6);
    const char* const modes[] = {"linear", "linear", "linear", "still", "off"};
    say(text("kind %s%s %u %c %d %d %d %d ", name, fixed ? "_fixed" : "", id, base, items, node, !fixed, !one_in(4))
        + (armour ? std::to_string(bits(most)) + " " + std::to_string(bits(wreck)) : "- 0")
        + text(" %c %u %s %d %d %s", net, bits(one_in(5) ? -1.0f : 1.0f), modes[below(5)], one_in(5), own_id, class_name)
        + (base == 'T' ? some_limits() : ""));
}

static void scenario()
{
    made.clear(); writers.clear();
    alive = true;
    last_place = any_vec(500);
    const bool recording = one_in(5);
    say(string("new ") + (recording ? "recording" : "game"));
    const int carried = one_in(4) ? 14 + below(60) : below(14);
    vector<string> names;
    const auto entry = [&](int which) {
        say(text("entry %s %d ", kinds[templates[which]].name.c_str(), below(9) - 1) + words(any_place(4)));
    };
    kind_line("crate", CID_SimpleObjectTemplate, "Simple", 'S', 'O', 0);                    // 0
    kind_line("lamp", CID_SimpleObjectTemplate, "Simple", 'S', one_in(2) ? 'O' : '-', 0);   // 1
    kind_line("winch", CID_GenericFireArmTemplate, "GenericFireArm", 'S', 'O', 0);          // 2
    kind_line("turret", CID_RotationalBundleTemplate, "RotationalBundle", 'T', 'O', 0);     // 3
    kind_line("eyepiece", CID_CameraTemplate, "Camera", 'T', 'O', 0);                       // 4
    kind_line("motor", CID_EngineTemplate, "Engine", 'T', 'O', 0);                          // 5
    kind_line("walker", CID_SoldierTemplate, "Soldier", 'B', 'S', carried);                 // 6
    if (one_in(3)) entry(below(3));
    kind_line("canopy", CID_ParachuteTemplate, "Parachute", 'B', 'O', 0);                   // 7
    kind_line("barrel", CID_SupplyObjectTemplate, "SupplyObject", 'B', 'O', 0);             // 8
    kind_line("bag", CID_KitTemplate, "Kit", 'B', 'K', 0);                                  // 9
    if (one_in(3)) entry(0);
    // A seat on a vehicle that asks for an id of its own gets none, and with something below it the C++ stops the game.
    const bool lonely = one_in(4);
    kind_line("bench", CID_PlayerControlObjectTemplate, "PlayerControlObject", 'B', 'O', 0, lonely); // 10
    if (!lonely) for (int i = below(3); i--; ) entry(below(6));
    kind_line("cart", CID_PlayerControlObjectTemplate, "PlayerControlObject", 'B', 'O', 0); // 11
    for (int i = 1 + below(4); i--; ) entry(one_in(3) ? 10 : below(6));
    // So many equal parts that what is kept of them does not fit into one baseline.
    if (one_in(5) && !kinds[templates[0]].info->getIsUnique()) for (int i = 13 + below(9); i--; ) entry(0);
    kind_line("raft", CID_BundleTemplate, "Bundle", 'B', 'O', 0);                           // 12
    for (int i = below(4); i--; ) entry(below(6));
    kind_line("eye", CID_FreeCameraTemplate, "FreeCamera", 'B', 'O', 0);                    // 13
    say(text("ways %d %d", below(5), below(5)));
    for (int i = 0; i < 3; ++i) say(text("person %d %d", i, below(2)));

    const auto spawn = [&](int which) {
        const size_t had = objectManager->m_allRegisteredObjects.empty() ? 0 : objectManager->m_allRegisteredObjects.rbegin()->first;
        // One damaged bit would turn id 1 into the id of the team scores, which are not registered on this side.
        static unsigned next;
        if (made.empty()) next = 3;
        const unsigned net = one_in(5) ? 0 : next;
        next += 12;
        say(text("spawn %d %u ", which, net) + words(any_place(500)));
        if (!alive) return;
        const auto first = objectManager->m_allRegisteredObjects.upper_bound(had);
        if (first == objectManager->m_allRegisteredObjects.end()) return;
        IObject* o = first->second;
        while (o->getParent()) o = o->getParent();
        const Made m = {number_of(o), which, false};
        made.push_back(m);
    };
    for (int which : {6, 6, 2, 2, 2, 9, 11, 7, 8}) spawn(which);
    for (int i = below(5); i--; ) spawn(below(14));
    if (!alive) return;
    int item[3];
    for (int& n : item) n = below(carried + 1);
    for (int i = 0; i < 2; ++i)
    {
        say(text("crew %u %d - %s", made[i].number, one_in(4) ? -1 : i, one_in(4) ? "-" : std::to_string(made[5].number).c_str()));
        string guns = text("guns %u 0", made[i].number);
        for (int g = 2; g < 5; ++g) if (!one_in(3)) guns += text(" %u %d", made[g].number, item[g - 2]);
        say(guns);
    }
    say(text("guns %u %d %u %d %u %d", made[6].number, below(3), made[2].number, item[0], made[3].number, item[1]));
    if (one_in(2)) say(text("crew %u 2 %u -", made[6].number, made[1].number));
    for (int i = 0; i < 7; ++i) made[i].busy = true;
    if (one_in(2)) say(text("local 0 %s %u", one_in(2) ? "-" : std::to_string(made[6].number).c_str(), made[0].number));
    if (one_in(4)) say(text("times %d %d %d", 50 * below(5), 100 * below(15), 1 + below(2)));

    unsigned tick = 100 + below(100000);
    const int damaged = one_in(4) ? 1 + below(4) : 0;
    const int steps = 10 + below(30);
    for (int i = 0; i < steps && alive; ++i)
    {
        const Made m = made[below(made.size())];
        const string who = std::to_string(m.number);
        const int k = below(100);
        if (k < 45)
        {
            tick += one_in(12) ? 40 : one_in(9) ? 0 : 1 + below(4);
            last_place = near(last_place, 3);
            message(tick, recording, damaged && i > steps / 2 ? damaged : 0);
        }
        else if (k < 80) say(text("guess %d", int(tick * 1000.0 / 30) + (one_in(6) ? below(1800) : below(160)) - (one_in(9) ? 100 : 0)));
        else if (k < 83) say("single " + who + text(" %u %d", bits(tick * 1000.0f / 30 + below(200)), below(2)));
        else if (k < 85) say("again " + who);
        else if (k < 87) say("owner " + who + text(" %d", below(6) - 2));
        else if (k < 88 && one_in(2))
        {
            // What waits in the pool is moved by nobody, so it is there for one message only.
            say("pooled " + who + " 1");
            message(++tick, recording, 0);
            say("pooled " + who + " 0");
        }
        else if (k < 88 && one_in(2) && !find(who)->getParent() && !find(std::to_string(made[0].number))->getParent())
        {
            // The server takes the id of an object back and gives it another one. Nobody may sit in it then: the C++
            // groups the parts once for each template, and reads past that list when a soldier is one part more.
            say("untold " + who);
            message(++tick, recording, 0);
            say("told " + who + text(" %d", 2000 + 12 * i));
        }
        else if (k < 88) say("ours " + who + text(" %d", below(2)));
        else if (k < 90) say(text("fall %u %d", made[below(2)].number, below(2)));
        else if (k < 92) say("node " + who + text(" %d ", below(8)) + words(any_vec(9)) + text(" %d", below(3) - 1));
        else if (k < 94) say("points " + who + text(" %u", bits(length(90))));
        else if (k < 96)
        {
            // A soldier takes a seat or leaves it.
            IObject* const s = find(std::to_string(made[0].number));
            if (s->getParent()) say(text("free %u", made[0].number));
            else say(text("stick %u %u", made[6].number, made[0].number));
        }
        else if (k < 98) spawn(below(14));
        else if (!m.busy)
        {
            for (size_t n = 0; n < made.size(); ++n) if (made[n].number == m.number) { made.erase(made.begin() + n); break; }
            writers.clear();
            say("gone " + who);
        }
        else say(text("person %d %d", below(3), below(2)));
    }
}

static int make(unsigned seed, int scenarios)
{
    dice_.seed(seed);
    while (scenarios--) scenario();
    for (const string& s : lines) puts(s.c_str());
    return 0;
}

int main(int argc, char** argv)
{
    std::signal(SIGABRT, aborted);
    std::signal(SIGSEGV, stopped);
    static Table class_table, decals, templates_table, game_table, client_table, names, clock;
    class_table.on(static_cast<IBase* (ClassManager::*)(unsigned, unsigned, IBase*)>(&ClassManager::createInstance),
                   +[](void*, unsigned, unsigned, IBase*) { return new_list(); })
        .on(&ClassManager::getSingleton, +[](void*, const string&) { return stand_in(decals); });
    classManager = as<ClassManager>(stand_in(class_table));
    static Table logic;
    logic.on(&IGameLogic::getTeamDropVehicle, +[](void*, int team) { return &drops[team - 1]; });
    gameLogic = as<IGameLogic>(stand_in(logic));
    templates_table.on(static_cast<IObjectTemplate* (ObjectTemplateManager::*)(const string&) const>(&ObjectTemplateManager::getTemplate), &find_template);
    objectTemplateManager = as<ObjectTemplateManager>(stand_in(templates_table));
    physicsNodeManager = as<PhysicsNodeManager>(stand_in(node_manager_table()));
    responsePhysicsManager = as<ResponsePhysicsManager>(stand_in(response_manager_table()));
    client_table.on(&IGameClient::handleControlObjectState, +[](StandIn*, io::BitStream*, unsigned short net, int seen, unsigned, float) {
        seen_move = seen;
        if (!playerManager->getLocalHumanPlayer()) return false;
        own_control = net;
        note(text("own moves again from %d for ", seen), net);
        return true;
    });
    game_table.on(&IGame::queryInterface, +[](StandIn*, unsigned iid) -> void* { return iid == IID_IGameClient ? stand_in(client_table) : 0; });
    game = as<IGame>(stand_in(game_table));
    SingletonServer::m_iNametagManager = as<INametagManager>(stand_in(names));
    g_system = as<System>(stand_in(clock));
    settings = new SettingsRepostitory;
    settings->boolSet("GSUseObjectCache", false);
    fill_tables();

    if (argc == 4 && !strcmp(argv[1], "make")) return make(strtoul(argv[2], 0, 10), atoi(argv[3]));
    if (argc != 3 || strcmp(argv[1], "play")) return 1;
    std::ifstream script(argv[2]);
    string line;
    bool on = true;
    while (std::getline(script, line))
    {
        ++line_number;
        if (line.compare(0, 3, "new") == 0) on = true;
        if (!on) continue;
        on = step(line);
        for (const string& s : out) { fputs(s.c_str(), stdout); fputc('\n', stdout); }
        out.clear();
    }
    return 0;
}
