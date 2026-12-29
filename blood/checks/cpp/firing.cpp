// Plays a script of triggers, reloads and changes of weapon on the game's own GenericFireArm, its six fire components
// and its ammunition, and prints every call they make and every field after every step.
// checks/programs/check_firing plays the same script in Blood and must print the same.
//
// Usage: firing <script>
//
// The object core around them is the game's own too (objects.cpp). The other parts of a weapon (zoom, recoil, spread,
// target, moves, sound, radio), the soldiers and seats that carry it, the players, the projectiles and the ropes are
// stand-ins: they write down each call and answer from the script.
#define main play_objects
#define checkIfObjectIntersects not_used_here  // the script answers instead
#include "objects.cpp"
#undef checkIfObjectIntersects
#undef main

#include "Animation/BoneAnimation/AnimationSystem.h"
#include "Game/IGame.h"
#include "Game/IGameClient.h"
#include "Game/Objects/DefaultAmmoCompTemplate.h"
#include "Game/Objects/ExplosivesFireCompTemplate.h"
#include "Game/Objects/Game/AnimatedBundle.h"
#include "Game/Objects/Game/RotationalBundle.h"
#include "AI/AIDLL/AI/Main/CommonSingletonServer.h"
#include "Game/Objects/Game/Soldier.h"
#include "Game/Objects/Game/TriggerManager.h"
#include "Game/Objects/GameLogicComp/IRadioGLComp.h"
#include "Game/Objects/GenericFireArmTemplate.h"
#include "Game/Objects/GrapplingHookRopeTemplate.h"
#include "Game/Objects/ICameraObject.h"
#include "Game/Objects/IWeaponHudComp.h"
#include "Game/Objects/IWeaponObject.h"
#include "Game/Objects/Projectiles/GenericProjectile.h"
#include "Game/Objects/Projectiles/GenericProjectileTemplate.h"
#include "Game/Objects/SingleFireCompTemplate.h"
#include "Game/Objects/SpawnObjectFireCompTemplate.h"
#include "Game/Objects/TemplateLeaves.h"
#include "Game/Objects/ThrownFireCompTemplate.h"
#include "Game/Objects/Weapons/AmmoComponents/DefaultAmmoComp.h"
#include "Game/Objects/Weapons/AmmoComponents/ReplenishingAmmoComp.h"
#include "Game/Objects/Weapons/AnimationComponents/AnimationComp.h"
#include "Game/Objects/Weapons/FireComponents/ExplosivesFireComp.h"
#include "Game/Objects/Weapons/FireComponents/FireComp.h"
#include "Game/Objects/Weapons/FireComponents/LPFireComp.h"
#include "Game/Objects/Weapons/FireComponents/MultiFireComp.h"
#include "Game/Objects/Weapons/FireComponents/SingleFireComp.h"
#include "Game/Objects/Weapons/FireComponents/SpawnObjectFireComp.h"
#include "Game/Objects/Weapons/FireComponents/ThrownFireComp.h"
#include "Game/Objects/Weapons/GenericFireArm.h"
#include "Game/Objects/Weapons/RecoilComponents/WeaponBasedRecoilComp.h"
#include "Game/Objects/Weapons/ZoomComponents/ZoomComp.h"
#include "Physics/CollisionManager.h"
#include "Physics/HeightmapCluster.h"
#include "Physics/SoldierResponse.h"

static string join(const Words& w, size_t from)
{
    string s;
    for (size_t i = from; i < w.size(); ++i) s += (i > from ? " " : "") + w[i];
    return s;
}
static float real(const string& s) { return from_bits(s); }
static string spaced(const Vec3& v) { return text("%u %u %u", bits(v.x), bits(v.y), bits(v.z)); }

// The world around a shot.

static struct World
{
    float ground, water, rope_radius;
    IObject* below;
    vector<IObject*> near, touched;
    bool fits, blocked, mesh;
    std::map<uint64_t, Vec3> speeds;
} around;

// What the script made, by the order in which it did. A number stays when the object is gone.
static vector<unsigned> made;
static IObject* object_numbered(unsigned number)
{
    const auto it = objectManager->m_allRegisteredObjects.find(number);
    return it == objectManager->m_allRegisteredObjects.end() ? 0 : it->second;
}
static IObject* object_at(const string& s)
{
    if (s == "-" || size_t(number(s)) >= made.size()) return 0;
    return object_numbered(made[number(s)]);
}
static vector<IObject*> objects_at(const string& s)
{
    vector<IObject*> found;
    if (s != "-") for (const string& k : split(s, ',')) if (IObject* o = object_at(k)) found.push_back(o);
    return found;
}
static unsigned id_of(const IObject* o) { return o ? o->getObjectId() : 0; }

// The weapons, by their place in the list. A new one takes the first free place.
static vector<GenericFireArm*> guns;
static int place_of(const IObject* o)
{
    for (; o; o = o->m_parent)
        for (size_t i = 0; i < guns.size(); ++i) if (guns[i] && static_cast<const IObject*>(guns[i]) == o) return int(i);
    return -1;
}
static GenericFireArm* gun_at(const string& s)
{
    IObject* o = object_at(s);
    for (GenericFireArm* g : guns) if (g && static_cast<IObject*>(g) == o) return g;
    return 0;
}

// The players' side.

struct Who
{
    IObject *vehicle, *soldier, *camera;
    bool living, man_down, first_person, outside, sprinting, sprinting_before;
    int ping, button;
    Mat4 outside_place;
    WeakPtr<world::IPlayer>::Ctrl* weak;
};
static std::map<const Person*, Who> who;
static world::IPlayer* player_at(const string& s)
{
    const int i = number(s);
    return s == "-" || i < 0 || size_t(i) >= people.size() ? 0 : reinterpret_cast<world::IPlayer*>(people[i]);
}
static int player_number(const world::IPlayer* p) { return p ? reinterpret_cast<const Person*>(p)->id : -1; }

static StandIn* camera_of(IObject* object, const Mat4* outside)
{
    struct Camera { StandIn head; const Mat4* outside; };
    static Table t;
    t.on(&ICameraObject::queryInterface, +[](StandIn* s, unsigned iid) -> void* { return iid == IID_IObject ? static_cast<void*>(s->object) : iid == IID_ICameraObject ? s : 0; })
        .on(&ICameraObject::getViewMode, +[](Camera* s) { return s->outside ? 2 : 0; })
        .on(&ICameraObject::getTransformation, +[](Camera* s, float) { return s->outside; });
    if (!object && !outside) return 0;
    return &(new Camera{{t.slots, 0, object, 0}, outside})->head;
}
static void extend_person_table()
{
    person_table()
        .on(&world::IPlayer::getWeakPtr, +[](Person* p) -> WeakPtr<world::IPlayer> {
            Who& w = who[p];
            if (!w.weak) { w.weak = static_cast<WeakPtr<world::IPlayer>::Ctrl*>(::operator new(sizeof *w.weak)); w.weak->refCount = 1; w.weak->target = reinterpret_cast<world::IPlayer*>(p); }
            WeakPtr<world::IPlayer> weak;
            weak.m_ctrl = w.weak;
            ++w.weak->refCount;
            return weak;
        })
        .on(&world::IPlayer::getVehicle, +[](Person* p) { return who[p].vehicle; })
        .on(&world::IPlayer::getDefaultVehicle, +[](Person* p) { return who[p].soldier; })
        .on(&world::IPlayer::getIsAlive, +[](Person* p) { return who[p].living; })
        .on(&world::IPlayer::getIsManDown, +[](Person* p) { return who[p].man_down; })
        .on(&world::IPlayer::getPing, +[](Person* p) { return unsigned(who[p].ping); })
        .on(&world::IPlayer::getCamera, +[](Person* p) { return camera_of(who[p].camera, who[p].outside ? &who[p].outside_place : 0); })
        .on(&world::IPlayer::hasFirstPersonView, +[](Person* p) { return who[p].first_person; })
        .on(&world::IPlayer::getSprintState, +[](Person* p) { return who[p].sprinting; })
        .on(&world::IPlayer::getSprintStateLastTick, +[](Person* p) { return who[p].sprinting_before; })
        .on(&world::IPlayer::setCurrentFiringButton, +[](Person* p, int button) { who[p].button = button; })
        .on(&world::IPlayer::getCurrentFiringButton, +[](Person* p) { return who[p].button; });
}
static const Person* counted_for;
void PlayerScoreData::addBulletsFired(unsigned id, int count)
{
    int player = -1;
    for (const Person* p : people) if (p->score == this) player = p->id;
    note(text("bullets %d of %d with ", count, player), id);
}

// The soldiers and seats. Only what a weapon asks of them has a body here.

struct Seat
{
    world::IPlayer* player = 0;
    int team = 0, pose = 0;
    IObject *weapons[2] = {0, 0}, *camera = 0, *occupant = 0;
    bool active = false, can_fire = true, ground = true, was = true, on_object = false;
    vector<int> toggled;
    vector<IObject*> seats;
};
// The game's constructor makes the soldier's moves, sounds and body, which are not here.
Soldier::Soldier(const SoldierTemplate* t) : Bundle(reinterpret_cast<const BundleTemplate*>(t)), m_refCount(1) {}
Soldier::~Soldier() {}
SprintState::SprintState() {}

struct Holder : Soldier
{
    Seat seat;
    std::map<int, IPlayerControlObject*> pcos;
    explicit Holder(const BundleTemplate* t) : Soldier(reinterpret_cast<const SoldierTemplate*>(t))
    {
        // The body of a soldier, as far as a weapon looks at it: whether it stands on the ground.
        StandIn* body = static_cast<StandIn*>(calloc(1, sizeof(SoldierResponsePhysics) + sizeof(StandIn)));
        static Table table;
        body->table = table.slots;
        m_responsePhysics = reinterpret_cast<decltype(m_responsePhysics)>(body);
    }
    bool is_soldier() const { return getTemplate()->getClassID() == CID_SoldierTemplate; }
    static void operator delete(void*) {}
    void addRef() { Bundle::addRef(); }
    int getRef() { return Bundle::getRef(); }
    int release() { return Bundle::release(); }
    void* queryInterface(unsigned iid) const
    {
        Holder* self = const_cast<Holder*>(this);
        if (iid == IID_IPlayerControlObject) return static_cast<IPlayerControlObject*>(self);
        if (iid == IID_ISoldier) return is_soldier() ? static_cast<ISoldier*>(self) : 0;
        return Bundle::queryInterface(iid);
    }
    void init() { Bundle::init(); }
    void disableCachedObject() { Bundle::disableCachedObject(); }
    void enableCachedObject() { Bundle::enableCachedObject(); }
    void destroy(bool force) { Bundle::destroy(force); }
    void handleVisualUpdate(float a, float b) { Bundle::handleVisualUpdate(a, b); }
    void handleFrameUpdate(float a) { Bundle::handleFrameUpdate(a); }
    void handleUpdate(float dt, unsigned flags) { Bundle::handleUpdate(dt, flags); }
    void removeChild(IObject* child) { Bundle::removeChild(child); }
    void handleMessage(TemplateMessage m, world::IPlayer* p, bool r) { Bundle::handleMessage(m, p, r); }
    void initNetworkableComp() {}

    world::IPlayer* getOccupingPlayer() const { return seat.player; }
    IObject* getOccupingObject() const { return seat.occupant; }
    ICameraObject* getActiveCamera() { return as<ICameraObject>(camera_of(seat.camera, 0)); }
    std::map<int, IPlayerControlObject*>* getPcos()
    {
        pcos.clear();
        for (IObject* o : seat.seats) pcos[int(pcos.size())] = static_cast<Holder*>(o);
        return &pcos;
    }
    IObject* getActiveWeapon(int i) const { return seat.weapons[i]; }
    void setActiveWeapon(IObject* weapon, int) { note(text("soldier %u takes ", getObjectId()), place_of(weapon)); }
    int getTeam() { return seat.team; }
    bool isChildSoldierActive() const { return seat.active; }
    bool checkSpecialToggleLastUpdate(io::PlayerInputMap button)
    {
        for (int b : seat.toggled) if (b == int(button)) return true;
        return false;
    }
    SoldierPose getPose() const { return SoldierPose(seat.pose); }
    bool getCanFireWeapon() const { return seat.can_fire; }
    void dropWeaponFx(bool, Vec3& speed, int lod) { note(text("weapon falls %s %d from ", spaced(speed).c_str(), lod), getObjectId()); }
};
static Holder* holder(IObject* o)
{
    const unsigned id = o ? o->getTemplate()->getClassID() : 0;
    return id == CID_SoldierTemplate || id == CID_PlayerControlObjectTemplate ? static_cast<Holder*>(o) : 0;
}

struct CameraBundle : Tested<Bundle>
{
    explicit CameraBundle(const BundleTemplate* t) : Tested<Bundle>(t) {}
    void* queryInterface(unsigned iid) const { return iid == IID_ICameraObject ? const_cast<CameraBundle*>(this) : Tested<Bundle>::queryInterface(iid); }
};

// The projectiles: what a weapon does to one.

GenericProjectile::GenericProjectile(const GenericProjectileTemplate* t) : Bundle(t), m_refCount(1), m_template(t), m_localPredict(false) {}
GenericProjectile::~GenericProjectile() {}
IProjectileObject::IProjectileObject() : m_weakControl(0) {}
IProjectileObject::~IProjectileObject() {}

struct Shot : GenericProjectile
{
    world::IPlayer* player = 0;
    explicit Shot(const GenericProjectileTemplate* t) : GenericProjectile(t) {}
    const GenericProjectileTemplate* kind() const { return static_cast<const GenericProjectileTemplate*>(getTemplate()); }
    void tell(const string& what) { note("projectile " + what + " of ", getObjectId()); }
    static void operator delete(void*) {}
    // The charges of a weapon are in a set by address, so a later one has to lie higher.
    static void* operator new(size_t size)
    {
        static char* next = static_cast<char*>(aligned_alloc(4096, size_t(1) << 30));
        char* at = next;
        next += (size + 63) & ~size_t(63);
        return at;
    }
    void addRef() { Bundle::addRef(); }
    int getRef() { return Bundle::getRef(); }
    int release() { return Bundle::release(); }
    void* queryInterface(unsigned iid) const
    {
        if (iid == IID_IProjectileObject) return static_cast<IProjectileObject*>(const_cast<Shot*>(this));
        return Bundle::queryInterface(iid);
    }
    void init() { Bundle::init(); }
    void disableCachedObject() { Bundle::disableCachedObject(); }
    void enableCachedObject() { Bundle::enableCachedObject(); }
    void destroy(bool force) { Bundle::destroy(force); }
    void handleVisualUpdate(float a, float b) { Bundle::handleVisualUpdate(a, b); }
    void handleUpdate(float dt, unsigned flags) { Bundle::handleUpdate(dt, flags); }
    void handleMessage(TemplateMessage m, world::IPlayer* p, bool r) { Bundle::handleMessage(m, p, r); }
    void initNetworkableComp() {}
    float getVisualBoundingRadius() const { return Bundle::getVisualBoundingRadius(); }

    void setLocalPredict(bool) { m_localPredict = true; tell("guess"); }
    bool getLocalPredict() const { return m_localPredict; }
    void setPlayer(world::IPlayer* p) { player = p; tell(text("player %d", player_number(p))); }
    world::IPlayer* getPlayer() const { return player; }
    void setTeam(int team) { tell(text("team %d", team)); }
    void setLauncherWeapon(IObject* o) { tell(text("weapon %u", id_of(o))); }
    void setLauncherVehicle(IObject* o) { tell(text("vehicle %u", id_of(o))); }
    void setAssistPlayers(std::list<WeakPtr<world::IPlayer> > helpers)
    {
        string s = "helpers";
        for (const WeakPtr<world::IPlayer>& p : helpers) s += text(" %d", player_number(p.get()));
        tell(s);
    }
    void activate() { tell("activate"); }
    void initOnLaunch() { tell("launch"); }
    void setUnderWater(float depth) { tell(text("depth %u", bits(depth))); }
    void turnIntoTracer(bool) { tell("tracer"); }
    void setAssociatedTracer(IProjectileObject* tracer) { tell(text("tracer is %u", static_cast<Shot*>(tracer)->getObjectId())); }
    void setCountHit(bool counts) { tell(text("counts %d", counts)); }
    bool hasTracer() const { return !kind()->m_tracerTemplateName.empty(); }
    int getTracerInterval() const { return kind()->m_tracerInterval; }
    float getWaterVelocityDecreaseMod() const { return kind()->m_field204; }
};

// The other parts of a weapon.

static string sign(bool b) { return b ? "1" : "0"; }
static void tell(StandIn* s, const string& what) { note(what + " at gun ", place_of(s->object)); }
static string shot_text(const WeaponFireEvent& e, bool each)
{
    string s = text("shot %d %d %d %d %d %u %s %s", e.fireCount, e.sequenceNumber, int(e.requestedStateAboveTwo), int(e.componentState), int(e.fireRate),
                    bits(e.fireStrength), spaced(e.start).c_str(), spaced(e.end).c_str());
    if (each) s += text(" %d %d %u", e.projectileIndex, int(e.dummyProjectile), id_of(e.projectile));
    return s;
}
static bool bit(StandIn* s, int n) { return s->number >> n & 1; }
static bool yes() { return true; }

static Table& zoom_table()
{
    typedef IWeaponZoomComp Z;
    static Table t;
    t.on(&Z::preEnable, &yes).on(&Z::isSelectable, &yes)
        .on(&Z::busy, +[](StandIn* s) { tell(s, "zoom busy"); return bit(s, 0); })
        .on(&Z::requestFire, +[](StandIn* s, bool c, bool second) { tell(s, "zoom may fire " + sign(c) + sign(second)); return !bit(s, 1); })
        .on(&Z::allowTargetSeek, +[](StandIn* s) { tell(s, "zoom may seek"); return !bit(s, 2); })
        .on(&Z::allowEffects, +[](StandIn* s) { tell(s, "zoom effects"); return !bit(s, 3); })
        .on(&Z::requestReload, +[](StandIn* s, bool asked) { tell(s, "zoom may reload " + sign(asked)); return !bit(s, 4); })
        .on(&Z::reload, +[](StandIn* s, int state) { tell(s, text("zoom reload %d", state)); })
        .on(&Z::fireComplete, +[](StandIn* s, unsigned tick) { tell(s, text("zoom fired %u", tick)); })
        .on(&Z::updateComponent, +[](StandIn* s, float dt, unsigned flags) { tell(s, text("zoom update %u %u", bits(dt), flags)); })
        .on(&Z::getSignalToggle, +[](StandIn* s) { tell(s, "zoom wants to toggle"); return bit(s, 5); })
        .on(&Z::getCameraNr, +[](StandIn* s) { tell(s, "zoom camera"); return int(s->number >> 6 & 3); })
        .on(&Z::canZoom, +[](StandIn* s) { tell(s, "zoom can"); return bit(s, 8); })
        .on(&Z::getInput, +[](StandIn* s) { tell(s, "zoom input"); return bit(s, 9) ? 31 : 8; })
        .on(&Z::toggle, +[](StandIn* s, int message) { tell(s, text("zoom toggle %d", message)); s->number ^= 0x40; })
        .on(&Z::setCameraNr, +[](StandIn* s, int camera) { tell(s, text("zoom set %d", camera)); })
        .on(&Z::postFire, +[](StandIn* s, WeaponFireEvent& e) { tell(s, "zoom " + shot_text(e, true)); })
        .on(&Z::enable, +[](StandIn* s) { tell(s, "zoom on"); })
        .on(&Z::disable, +[](StandIn* s) { tell(s, "zoom off"); })
        .on(&Z::changeViewMode, +[](StandIn* s) { tell(s, "zoom view"); });
    return t;
}
static Table& recoil_table()
{
    typedef IWeaponRecoilComp R;
    static Table t;
    t.on(&R::preEnable, &yes).on(&R::isSelectable, &yes).on(&R::requestFire, &yes).on(&R::requestReload, &yes)
        .on(&R::initComponent, +[](StandIn* s, WeaponInitEvent&) { tell(s, "recoil init"); })
        .on(&R::updateComponent, +[](StandIn* s, float dt, unsigned flags) { tell(s, text("recoil update %u %u", bits(dt), flags)); })
        .on(&R::setZoom, +[](StandIn* s, int zoom) { tell(s, text("recoil zoom %d", zoom)); })
        .on(&R::postFire, +[](StandIn* s, WeaponFireEvent& e) { tell(s, "recoil " + shot_text(e, true)); })
        .on(&R::disable, +[](StandIn* s) { tell(s, "recoil off"); });
    return t;
}
static Table& spread_table()
{
    typedef IWeaponDeviationComp D;
    static Table t;
    t.on(&D::preEnable, &yes).on(&D::isSelectable, &yes).on(&D::requestFire, &yes).on(&D::requestReload, &yes)
        .on(&D::setAIDeviation, +[](StandIn* s, float spread) { tell(s, text("spread bot %u", bits(spread))); })
        .on(&D::setZoom, +[](StandIn* s, int zoom) { tell(s, text("spread zoom %d", zoom)); })
        .on(&D::postFire, +[](StandIn* s, WeaponFireEvent& e) { tell(s, "spread " + shot_text(e, true)); });
    return t;
}
static Table& target_table()
{
    typedef IWeaponTargetComp T;
    static Table t;
    t.on(&T::preEnable, &yes).on(&T::isSelectable, &yes)
        .on(&T::initComponent, +[](StandIn* s, WeaponInitEvent&) { tell(s, "target init"); })
        .on(&T::reset, +[](StandIn* s) { tell(s, "target reset"); })
        .on(&T::enable, +[](StandIn* s) { tell(s, "target on"); })
        .on(&T::disable, +[](StandIn* s) { tell(s, "target off"); })
        .on(&T::requestFire, +[](StandIn* s, bool c, bool second) { tell(s, "target may fire " + sign(c) + sign(second)); return !bit(s, 0); })
        .on(&T::requestReload, +[](StandIn* s, bool asked) { tell(s, "target may reload " + sign(asked)); return !bit(s, 1); })
        .on(&T::reload, +[](StandIn* s, int state) { tell(s, text("target reload %d", state)); })
        .on(&T::postFire, +[](StandIn* s, WeaponFireEvent& e) { tell(s, "target " + shot_text(e, true)); })
        .on(&T::fireStop, +[](StandIn* s, bool second) { tell(s, "target stop " + sign(second)); })
        .on(&T::setZoom, +[](StandIn* s, int zoom) { tell(s, text("target zoom %d", zoom)); })
        .on(&T::setAllowTargetSeek, +[](StandIn* s, bool allowed) { tell(s, "target seek " + sign(allowed)); })
        .on(&T::updateComponent, +[](StandIn* s, float dt, unsigned flags) { tell(s, text("target update %u %u", bits(dt), flags)); })
        .on(&T::setWeaponState, +[](StandIn* s, unsigned state) { tell(s, text("target set %u", state)); })
        .on(&T::getWeaponState, +[](StandIn* s) { tell(s, "target state"); return unsigned(bit(s, 2)); })
        .on(&T::setCurrentProjectile, +[](StandIn* s, IObject* o) { tell(s, text("target projectile %u", id_of(o))); })
        .on(&T::projectileWasReset, +[](StandIn* s, IObject* o) { tell(s, text("target lost %u", id_of(o))); })
        .on(&T::getDynamicVelocity, +[](StandIn* s) { tell(s, "target speed"); return bit(s, 3) ? 90.5f : -1.0f; });
    return t;
}
// The weapon's own moves and sound have the mark 0, those of its other object 1.
static string mark(StandIn* s) { return s->radius != 0 ? "1" : "0"; }
static Table& moves_table()
{
    typedef IWeaponAnimationComp M;
    static Table t;
    t.on(&M::preEnable, &yes).on(&M::isSelectable, &yes).on(&M::requestReload, &yes)
#define MOVES(words) tell(s, "moves" + mark(s) + " " + words)
        .on(&M::busy, +[](StandIn* s) { MOVES("busy"); return bit(s, 0); })
        .on(&M::requestFire, +[](StandIn* s, bool c, bool second) { MOVES("may fire " + sign(c) + sign(second)); return !bit(s, 1); })
        .on(&M::updateOnZooming, +[](StandIn* s, int zoom) { MOVES(text("zooming %d", zoom)); })
        .on(&M::updateOnFiring, +[](StandIn* s, int state) { MOVES(text("firing %d", state)); })
        .on(&M::reload, +[](StandIn* s, int state) { MOVES(text("reload %d", state)); })
        .on(&M::postReload, +[](StandIn* s) { MOVES("reloaded"); })
        .on(&M::fireComplete, +[](StandIn* s, unsigned tick) { MOVES(text("fired %u", tick)); })
        .on(&M::updateComponent, +[](StandIn* s, float dt, unsigned flags) { MOVES(text("update %u %u", bits(dt), flags)); })
        .on(&M::getSignalDelayShiftStarted, +[](StandIn* s) { MOVES("bolt"); return bit(s, 2); })
        .on(&M::enable, +[](StandIn* s) { MOVES("on"); })
        .on(&M::disable, +[](StandIn* s) { MOVES("off"); })
        .on(&M::setAmmoLeft, +[](StandIn* s, int left) { MOVES(text("ammo %d", left)); })
        .on(&M::postFire, +[](StandIn* s, WeaponFireEvent& e) { MOVES(shot_text(e, false)); })
        .on(&M::fireStop, +[](StandIn* s, bool second) { MOVES("stop " + sign(second)); })
        .on(&M::postSwitchFireRate, +[](StandIn* s, int before) { MOVES(text("rate was %d", before)); });
    return t;
}
static Table& sound_table()
{
    typedef IWeaponSoundComp S;
    static Table t;
    t.on(&S::preEnable, &yes).on(&S::isSelectable, &yes).on(&S::requestFire, &yes).on(&S::requestReload, &yes)
#define SOUND(words) tell(s, "sound" + mark(s) + " " + words)
        .on(&S::initComponent, +[](StandIn* s, WeaponInitEvent&) { SOUND("init"); })
        .on(&S::setAlternateParent, +[](StandIn* s, GenericFireArm*) { SOUND("parent"); })
        .on(&S::stop, +[](StandIn* s) { SOUND("stop"); })
        .on(&S::fireStop, +[](StandIn* s, bool second) { SOUND("fire stop " + sign(second)); })
        .on(&S::postReload, +[](StandIn* s) { SOUND("reloaded"); })
        .on(&S::reload, +[](StandIn* s, int state) { SOUND(text("reload %d", state)); })
        .on(&S::enable, +[](StandIn* s) { SOUND("on"); })
        .on(&S::disable, +[](StandIn* s) { SOUND("off"); })
        .on(&S::postSwitchFireRate, +[](StandIn* s, int before) { SOUND(text("rate was %d", before)); })
        .on(&S::outOfAmmo, +[](StandIn* s, bool first) { SOUND("empty " + sign(first)); })
        .on(&S::postFire, +[](StandIn* s, WeaponFireEvent& e) { SOUND(shot_text(e, false) + text(" %d", e.maxProjectilesToFire)); })
        .on(&S::getNoisy, +[](StandIn* s) { SOUND("noisy"); return bit(s, 0); })
        .on(&S::getMaxSoundsPerBurst, +[](StandIn* s) { SOUND("most"); return int(s->number >> 1 & 7) - 1; })
        .on(&S::toggleCamera, +[](StandIn* s) { SOUND("camera"); });
    return t;
}
static Table& radio_table()
{
    static Table t;
    t.on(&IRadioGLComp::setUseMessageEnabled, +[](StandIn* s, bool on) { tell(s, "radio allow " + sign(on)); })
        .on(&IRadioGLComp::playFailMessage, +[](StandIn* s, bool first) { tell(s, "radio fail " + sign(first)); })
        .on(&IRadioGLComp::playUseMessage, +[](StandIn* s, bool first) { tell(s, "radio use " + sign(first)); });
    return t;
}
static Table& hud_table()
{
    static Table t;
    t.on(&IWeaponHudComp::setLockState, +[](StandIn* s, int) { note("lock cleared ", place_of(s->object)); });
    return t;
}

// One of these as a component, which its template puts on every object.
struct Plug : IObjectComponent
{
    unsigned id; StandIn* face; int refs;
    Plug(unsigned id, StandIn* face) : id(id), face(face), refs(1) {}
    void addRef() { ++refs; }
    int getRef() { return refs; }
    int release() { return --refs; }
    void* queryInterface(unsigned iid) const { return iid == id ? static_cast<void*>(face) : iid == IID_IObjectComponent ? const_cast<Plug*>(this) : 0; }
    unsigned getInterfaceID() const { return id; }
    void init(IObject*) {}
    void destroy() {}
    void setObject(IObject* o) { face->object = o; }
    IObject* getObject() const { return face->object; }
    bool hasUpdate() const { return false; }
    void handleUpdate(float) {}
    void handleMessage(TemplateMessage, world::IPlayer*, bool) {}
};
struct PlugTemplate : IObjectTemplateComponent
{
    unsigned id; Table* table; unsigned answers; bool of_other;
    PlugTemplate(unsigned id, Table& table, unsigned answers, bool of_other) : id(id), table(&table), answers(answers), of_other(of_other) {}
    void addRef() {}
    int getRef() { return 1; }
    int release() { return 1; }
    void* queryInterface(unsigned iid) const { return iid == IID_IObjectTemplateComponent ? const_cast<PlugTemplate*>(this) : 0; }
    unsigned getClassID() const { return id; }
    unsigned getInterfaceID() { return id; }
    IObjectComponent* createComponent() { return new Plug(id, stand_in(*table, answers, 0, of_other)); }
    void objectCreated(IObject*) {}
    void objectDestroyed(IObject*) {}
    void setTemplate(IObjectTemplate*) {}
    void* queryImplementation(unsigned) { return 0; }
};

// The weapon itself is the game's own class.

static dice::anim::IAnimationSystem* moves_of_hands(IObject* o)
{
    static Table t;
    t.on(&dice::anim::IAnimationSystem::disable, +[](StandIn* s, bool) { note("still ", s->object->getObjectId()); });
    return as<dice::anim::IAnimationSystem>(stand_in(t, 0, o));
}
// Only the field that says whose input turns it is used of a RotationalBundle, so it has room for that.
struct TurningPart : Tested<Bundle>
{
    char rest[sizeof(RotationalBundle)];
    explicit TurningPart(const BundleTemplate* t) : Tested<Bundle>(t) { memset(rest, 0, sizeof rest); }
};
struct Weapon : Tested<GenericFireArm>
{
    explicit Weapon(const GenericFireArmTemplate* t) : Tested<GenericFireArm>(t)
    {
        size_t at = 0;
        while (at < guns.size() && guns[at]) ++at;
        if (at == guns.size()) guns.push_back(0);
        guns[at] = this;
        m_animationSystems[0] = moves_of_hands(this);
        // The constructor leaves these as they are in memory. They are written before they are read.
        m_syncedAmmoInMag = m_syncedCurrentNrOfMags = m_syncedCamera = 0;
        m_syncedFireRate = FireRate(0);
        m_syncedFlags = 0;
        m_syncedHeat = 0;
    }
    ~Weapon()
    {
        for (GenericFireArm*& g : guns) if (g == this) g = 0;
        m_animationSystems[0] = 0;
    }
    void initNetworkableComp() {}
};
struct OtherObject : Tested<AnimatedBundle>
{
    explicit OtherObject(const AnimatedBundleTemplate* t) : Tested<AnimatedBundle>(t) { m_animationSystems[0] = moves_of_hands(this); }
    ~OtherObject() { m_animationSystems[0] = 0; }
};

// A template of the script. `net` marks one that the server sends to the clients.
/// The nodes of the object core, which write a speed in another way than a weapon does.
static Table& weapon_nodes()
{
    static Table t = node_table();
    t.on(&IPhysicsNode::setIsAwake, +[](StandIn* s) { note("wake ", s->number); })
        .on(&IPhysicsNode::getPositionalSpeed, +[](StandIn* s) -> const Vec3* { return &around.speeds[s->number]; })
        .on(&IPhysicsNode::getAbsolutePositionalSpeed, +[](StandIn* s) -> const Vec3* { return &around.speeds[s->number]; })
        .on(&IPhysicsNode::setPositionalSpeed, +[](StandIn* s, const Vec3& v) { note("speed " + spaced(v) + " of ", s->number); })
        .on(&IPhysicsNode::setRotationalSpeed, +[](StandIn* s, const Vec3& v) { note("spin " + spaced(v) + " of ", s->number); });
    return t;
}
template <class Base, class Made> struct Kind : TestedTemplate<Base, Made>
{
    IObject* createObject() const { return new Made(this); }
    void setPhysicsNodeComponent(IObject* o) const
    {
        if (this->extra.node) o->setComponent(IID_IPhysicsNode, as<IBase>(stand_in(weapon_nodes(), 1000 + o->getObjectId())));
    }
};

// The templates.

struct Declared { FireCompTemplate* fire; AmmoCompTemplate* ammo; GenericFireArmTemplate* gun; GenericProjectileTemplate* shell; };
static std::map<ObjectTemplate*, Declared> declared;

static void add_part(ObjectTemplate* t, const string& what, unsigned answers, bool of_other)
{
    const auto plug = [&](unsigned id, Table& table) { t->setComponent(id, new PlugTemplate(id, table, answers, of_other)); };
    if (what == "zoom") plug(IID_IWeaponZoomComp, zoom_table());
    else if (what == "recoil") plug(IID_IWeaponRecoilComp, recoil_table());
    else if (what == "spread") plug(IID_IWeaponDeviationComp, spread_table());
    else if (what == "target") plug(IID_IWeaponTargetComp, target_table());
    else if (what == "moves") plug(IID_IWeaponAnimationComp, moves_table());
    else if (what == "sound") plug(IID_IWeaponSoundComp, sound_table());
    else if (what == "radio") plug(IID_IRadioGLComp, radio_table());
    else { fprintf(stderr, "line %d: unknown part %s\n", line_number, what.c_str()); exit(2); }
}
static RandomDistribution spread_of(const Words& w, size_t i)
{
    // A number alone, or CRD_UNIFORM/least/most/0.
    const Words p = split(w[i], '/');
    RandomDistribution d;
    d.distribution = CRD_NONE;
    d.value = d.variation = 0;
    d.relative = false;
    if (p.size() < 2) { d.value = strtof(p[0].c_str(), 0); return d; }
    d.distribution = p[0] == "CRD_UNIFORM" ? CRD_UNIFORM : p[0] == "CRD_NORMAL" ? CRD_NORMAL : p[0] == "CRD_EXPONENTIAL" ? CRD_EXPONENTIAL : CRD_NONE;
    d.value = strtof(p[1].c_str(), 0);
    d.variation = strtof(p[2].c_str(), 0);
    d.relative = p[3] == "1";
    return d;
}
static io::PlayerInputMap button_of(const string& s)
{
    return io::PlayerInputMap(s == "PIFire" ? 8 : s == "PIAltFire" ? 31 : s == "PIFlareFire" ? 47 : 64);
}
static Vec3 slashed(const string& s)
{
    const Words p = split(s, '/');
    const Vec3 v = {strtof(p[0].c_str(), 0), strtof(p[1].c_str(), 0), strtof(p[2].c_str(), 0)};
    return v;
}
static void set_property(const Words& w)
{
    const Declared d = declared[templates.back()];
    const string& p = w[1];
    const string v = w.size() > 2 ? w[2] : "";
    const float f = strtof(v.c_str(), 0);
    const int n = atoi(v.c_str());
    GenericFireArmTemplate* const g = d.gun;
    FireCompTemplate* const c = d.fire;
    AmmoCompTemplate* const a = d.ammo;
    SingleFireCompTemplate* const single = dynamic_cast<SingleFireCompTemplate*>(c);
    ThrownFireCompTemplate* const thrown = dynamic_cast<ThrownFireCompTemplate*>(c);
    ExplosivesFireCompTemplate* const charge = dynamic_cast<ExplosivesFireCompTemplate*>(c);
    MultiFireCompTemplate* const multi = dynamic_cast<MultiFireCompTemplate*>(c);
    LPFireCompTemplate* const laser = dynamic_cast<LPFireCompTemplate*>(c);
#define SET(name, call) if (p == name) { call; return; }
    SET("projectiletemplate", g->m_projectileTemplateName = v)
    SET("secondaryprojectiletemplate", g->m_secondaryProjectileTemplateName = v)
    SET("keepprojectiles", g->m_keepProjectiles = f)
    SET("velocity", g->m_velocity = f)
    SET("weapontype", g->m_weaponType = n)
    SET("itemindex", g->setItemIndex(n))
    SET("itemtype", g->setItemType(n))
    SET("heataddwhenfire", g->m_heatAddWhenFire = f)
    SET("cooldownpersec", g->m_coolDownPerSec = f)
    SET("overheatpenalty", g->setOverheatPenalty(f))
    SET("inheritheatfromprimary", g->m_inheritHeatFromPrimary = n != 0)
    SET("hidefirstperson", g->m_setHideFirstPerson = n != 0)
    SET("delaytouse", g->setDelayToUse(f))
    SET("isselectable", g->m_isSelectable = n != 0)
    SET("forcesustainedfire", g->m_canInternalHandleMessage = n != 0)
    SET("blockinputonrotbundle", g->m_blockInputOnRotBundle = v)
    SET("fire.roundsperminute", c->setRoundsPerMinute(n))
    SET("fire.firestartdelay", c->setFireStartDelay(spread_of(w, 2)))
    SET("fire.firelaunchdelay", c->setFireLaunchDelay(f))
    SET("fire.fireinput", c->setFireInput(button_of(v)))
    SET("fire.altfireinput", c->setAltFireInput(button_of(v)))
    SET("fire.ignorefirebutton", c->setIgnoreFireButton(button_of(v)))
    SET("fire.batchsize", c->setBatchSize(n))
    SET("fire.burstsize", c->setBurstSize(n))
    SET("fire.addfirerate", c->addFireRate(FireRate(n)))
    SET("fire.projectilestartposition", c->setProjectileStartPosition(slashed(v)))
    SET("fire.fireincameradof", c->setFireInCameraDof(n != 0))
    SET("fire.fireincameradoflocked", c->setFireInCameraDofLocked(n != 0))
    SET("fire.maxprojectilesinworld", c->setMaxProjectilesInWorld(n))
    SET("ammo.autoreload", a->setAutoReload(n != 0))
    SET("ammo.instantreloadonenable", a->setInstantReloadOnEnable(n != 0))
    SET("ammo.magsize", a->setMagSize(n))
    SET("ammo.nrofmags", a->setNrOfMags(n))
    SET("ammo.reloadamount", a->setReloadAmount(n))
    SET("ammo.reloadtime", a->setReloadTime(f))
    SET("ammo.firstshotextratime", a->setExtraReloadTimeFirst(f))
    SET("ammo.lastshotextratime", a->setExtraReloadTimeLast(f))
    SET("ammo.changemagat", a->setChangeMagAt(f))
    SET("ammo.minimumtimeuntilreload", a->setMinimumTimeToReload(f))
    SET("ammo.togglewhennoammo", a->setToggleWhenNoAmmo(n != 0))
    SET("ammo.reloadwithoutplayer", a->setReloadWithoutPlayer(n != 0))
    if (single)
    {
        SET("fire.addtimeevent", single->addWeaponTimeEvent(WeaponTrigger(n), WeaponAction(atoi(w[3].c_str())), strtof(w[4].c_str(), 0)))
        SET("fire.hideweaponafterfiringdelay", single->setHideWeaponAfterFiringDelay(f))
        SET("fire.dropweaponafterfiringdelay", single->setDropWeaponAfterFiringDelay(f))
        SET("fire.showweaponafterreloaddelay", single->setShowWeaponAfterReloadDelay(f))
        SET("fire.hideweaponafterreloaddelay", single->setHideWeaponAfterReloadDelay(f))
        SET("fire.dropweaponafterreloaddelay", single->setDropWeaponAfterReloadDelay(f))
        SET("fire.droplod", single->setDropLod(n))
        SET("fire.hidelod", single->setHideLod(n))
        SET("fire.busyuntilbuttonrelease", single->setBusyUntilButtonRelease(n != 0))
        SET("fire.onlyfirewhenprone", single->setOnlyFireWhenProne(n != 0))
    }
    if (thrown)
    {
        SET("fire.firelaunchdelaysoft", thrown->setFireLaunchDelaySoft(f))
        SET("fire.timetoreachmaxstrengthslow", thrown->setTimeToReachMaxStrengthSlow(f))
        SET("fire.pullbacktime", thrown->setPullbackTime(f))
        SET("fire.showweaponafterreloaddelay", thrown->setShowWeaponAfterReloadDelay(f))
        SET("fire.projectilestartrotation", thrown->setProjectileStartRotation(slashed(v)))
        SET("fire.randomrotationspeed", thrown->setRandomRotationSpeed(f))
    }
    if (charge)
    {
        SET("fire.toggleweapontime", charge->setToggleWeaponTime(f))
        SET("fire.triggerchargestime", charge->setTriggerChargesTime(f))
        SET("fire.showweaponafterreloaddelay", charge->setShowWeaponAfterReloadDelay(f))
        SET("fire.detonatorobject", charge->setDetonatorObject(v))
    }
    if (multi)
    {
        SET("fire.addbarrelname", multi->addBarrelName(v))
        SET("fire.usedummyprojectiles", multi->setUseDummyProjectiles(n != 0))
    }
    if (laser) SET("fire.radiomessagedelay", laser->setRadioMessageDelay(f))
    fprintf(stderr, "line %d: unknown property %s\n", line_number, p.c_str());
    exit(2);
}
static void declare_firing(const Words& w)
{
    if (w[0] == "set") { set_property(w); return; }
    if (w[0] == "part") { add_part(templates.back(), w[1], flag_word(w[2]), false); return; }
    if (w[0] == "other")
    {
        ObjectTemplate* t = static_cast<ObjectTemplate*>(find_template(0, w[1]));
        add_part(t, w[2], flag_word(w[3]), true);
        return;
    }
    if (w[0] == "child")
    {
        BundleTemplate* b = static_cast<BundleTemplate*>(templates.back());
        b->addTemplate(w[1]);
        b->setTransformation(mat_at(w, 2), BundleTemplate::mActiveMemberId);
        return;
    }
    // kind NAME CLASS NODE NET ...
    const string& name = w[2];
    const Extra extra = {name == "Soldier" ? CID_SoldierTemplate : name == "Seat" ? CID_PlayerControlObjectTemplate
        : name == "Gun" ? CID_GenericFireArmTemplate : name == "Shell" ? CID_GenericProjectileTemplate
        : name == "Hook" ? CID_GrapplingHookRopeTemplate : name == "Rope" ? CID_ZiplineTemplate
        : name == "Target" ? CID_TriggerableTargetTemplate : name == "Turning" ? CID_RotationalBundleTemplate : CID_BundleTemplate,
        w[3] == "1", false, 0, false};
    ObjectTemplate* t;
    Declared d = {};
    if (name == "Gun")
    {
        auto* p = new Kind<GenericFireArmTemplate, Weapon>;
        p->extra = extra;
        const string& fire = w[5];
        const string& ammo = w[6];
        IObjectTemplateComponent* part = 0;
        if (fire == "Single") { auto* c = new SingleFireCompTemplate; d.fire = c; part = c; }
        if (fire == "Spawner") { auto* c = new SpawnObjectFireCompTemplate; d.fire = c; part = c; }
        if (fire == "Thrown") { auto* c = new ThrownFireCompTemplate; d.fire = c; part = c; }
        if (fire == "Explosives") { auto* c = new ExplosivesFireCompTemplate; d.fire = c; part = c; }
        if (fire == "Multi") { auto* c = new MultiFireCompTemplate; d.fire = c; part = c; }
        if (fire == "Laser") { auto* c = new LPFireCompTemplate; d.fire = c; part = c; }
        if (part) p->setComponent(IID_IWeaponFireComp, part);
        if (ammo == "Default") { auto* c = new DefaultAmmoCompTemplate; d.ammo = c; p->setComponent(IID_IWeaponAmmoComp, static_cast<IObjectTemplateComponent*>(c)); }
        p->setComponent(IID_IWeaponHudComp, new PlugTemplate(IID_IWeaponHudComp, hud_table(), 0, false));
        d.gun = p;
        t = p;
    }
    else if (name == "Shell")
    {
        auto* p = new Kind<GenericProjectileTemplate, Shot>;
        p->extra = extra;
        p->m_localPredictOnClient = w[5] == "1";
        p->m_timeToLive = spread_of(w, 6);
        p->m_tracerTemplateName = w[7] == "-" ? "" : w[7];
        p->m_tracerInterval = number(w[8]);
        p->m_field204 = strtof(w[9].c_str(), 0);
        d.shell = p;
        t = p;
    }
    else if (name == "Other") { auto* p = new Kind<AnimatedBundleTemplate, OtherObject>; p->extra = extra; t = p; }
    else if (name == "Soldier" || name == "Seat") { auto* p = new Kind<BundleTemplate, Holder>; p->extra = extra; t = p; }
    else if (name == "Camera") { auto* p = new Kind<BundleTemplate, CameraBundle>; p->extra = extra; t = p; }
    else if (name == "Turning")
    {
        auto* p = new Kind<BundleTemplate, TurningPart>;
        p->extra = extra;
        t = p;
    }
    else if (name == "Hook") { auto* p = new GrapplingHookRopeTemplate; t = p; }
    else if (name == "Rope")
    {
        // Only the fields and the class number of a ZiplineTemplate are looked at, so it lies in room enough for them.
        auto* p = new (calloc(1, sizeof(ZiplineTemplate) + 256)) Kind<SimpleObjectTemplate, Tested<SimpleObject> >;
        p->extra = extra;
        t = p;
    }
    else { auto* p = new Kind<BundleTemplate, Tested<Bundle> >; p->extra = extra; t = p; }
    t->m_templateName = w[1];
    t->m_flags = 0;
    if (w[4] == "1") t->m_networkableInfo = "made";
    declared[t] = d;
    templates.push_back(t);
    t->m_templateId = templates.size();
}

// There are no bots.
void* dice::hfe::ai::CommonSingletonServer::m_iBFCollisionHandler = 0;

// What the ropes and the meshes answer.

static unsigned template_place(const IObjectTemplate* t)
{
    for (size_t i = 0; i < templates.size(); ++i) if (static_cast<const IObjectTemplate*>(templates[i]) == t) return i;
    return 0;
}
bool ZiplineTemplate::createZiplineObject(world::IPlayer* player, Mat4& place, IObject* weapon)
{
    const Vec3 at = {place.m[12], place.m[13], place.m[14]};
    note(text("zipline %u of %d at %s from ", template_place(this), player_number(player), spaced(at).c_str()), id_of(weapon));
    return true;
}
bool ZiplineTemplate::checkForRopeCreation(world::IPlayer*, const Mat4& from, const Vec3& feet, Vec3&, bool, IObject*) const
{
    const Vec3 at = {from.m[12], from.m[13], from.m[14]};
    note(text("rope from %s %s ", spaced(at).c_str(), spaced(feet).c_str()), 0);
    return around.fits;
}
bool ZiplineTemplate::checkForVerticalObstruction(Soldier*) const { return around.blocked; }
GrapplingHookRope* GrapplingHookRopeTemplate::createGrapplingHookObject(world::IPlayer* player, Mat4& place, float complete)
{
    const Vec3 at = {place.m[12], place.m[13], place.m[14]};
    note(text("hook %u of %d at %s after ", template_place(this), player_number(player), spaced(at).c_str()), bits(complete));
    return 0;
}
namespace dice { namespace hfe { namespace world {
bool checkIfObjectIntersects(ICollisionMesh*, const Mat4&, IObject* o)
{
    for (IObject* t : around.touched) if (t == o) return true;
    return false;
}
extern ICollisionManager* collisionManager;
extern IBase* heightmapCluster;
extern TriggerManager* triggerManager;
void TriggerManager::handleEvent(TriggerType, IObject* o, int) { note("heard ", id_of(o)); }
} } }
struct Manager : ObjectManager
{
    bool intersectLine(IObject*& hit, Vec3&, Vec3&, int&, const Vec3&, const Vec3&, ObjectPredicator*, bool, bool, bool, bool, unsigned)
    {
        hit = around.below;
        return hit != 0;
    }
    using ObjectManager::getObjectsFromGrid;
    void getObjectsFromGrid(const Vec3&, float, vector<IObject*>& found, ObjectPredicator*) { found = around.near; }
};

// Playing.

static void start_firing()
{
    if (objectManager)
    {
        objectManager->deleteAllRegisteredObjects();
        out.clear();
    }
    guns.clear();
    made.clear();
    who.clear();
    declared.clear();
    around = World();
    around.ground = around.water = -10000;
    start_again();
    for (int category = 0; category < 12; ++category)
        for (unsigned id = 40; id < 90; ++id) eventManager->registerEvent(EventCategory(category), id, "event");
    *reinterpret_cast<void**>(objectManager) = *reinterpret_cast<void**>(new Manager);
}

static bool may_hang(IObject* parent, IObject* child)
{
    if (!parent || !child || parent == child || child->m_parent || parent->m_template == child->m_template) return false;
    for (IObject* o = parent; o; o = o->m_parent) if (o == child) return false;
    return true;
}
static void forget_references(IObject* gone)
{
    for (const auto& o : objectManager->m_allRegisteredObjects)
        if (Holder* h = holder(o.second))
        {
            for (IObject*& weapon : h->seat.weapons) if (weapon == gone) weapon = 0;
        }
}

static void ask(const string& what, long long answer) { out.push_back("= " + what + " " + std::to_string(answer)); }

/// What holds the weapons: a list that the weapon adds itself to, which belongs to the soldier and the seat.
static IObject* items()
{
    static Table table;
    table.on(&IBase::queryInterface, &only<IID_IItemContainerObject>);
    static StandIn* const list = stand_in(table);
    return as<IObject>(list);
}
static void gun_step(const Words& w, GenericFireArm* g)
{
    const string& op = w[0];
    if (op == "on") { ask("on", static_cast<IItemObject*>(g)->enableItem()); return; }
    if (op == "off") { static_cast<IItemObject*>(g)->disableItem(); return; }
    if (op == "tell") { g->handleMessage(TemplateMessage(number(w[2])), 0, w[3] == "1"); return; }
    if (op == "update") { g->handleUpdate(real(w[2]), flag_word(w[3])); return; }
    if (op == "take") { g->handlePickup(player_at(w[2]), items()); return; }
    if (op == "drop") { g->handleDrop(0, items()); return; }
    if (op == "sit") { g->setPlayer(player_at(w[2])); return; }
    if (op == "heat") { g->setHeat(real(w[2])); return; }
    if (op == "alone") { g->m_byte208 = w[2] == "1"; return; }
    if (op == "seed") { g->m_dword1C4 = number(w[2]); return; }
    if (op == "bits") { g->setFlags(flag_word(w[2])); return; }
    if (op == "camera") { g->setCamera(number(w[2])); return; }
    if (op == "sync")
    {
        WeaponState s;
        s.ammoInMag = number(w[2]);
        s.fireRate = FireRate(number(w[3]));
        s.currentNrOfMags = number(w[4]);
        s.camera = number(w[5]);
        s.flags = flag_word(w[6]);
        s.heat = real(w[7]);
        g->setStateSync(s);
        return;
    }
    if (op == "steer") { g->setCurrentProjectile(object_at(w[2])); return; }
    if (op == "lost" || op == "adopt" || op == "release")
    {
        // One of its own by its place in the list of what it shot, or any object.
        IObject* o = 0;
        FireComp* f = static_cast<FireComp*>(g->m_fireComp);
        if (f && !f->m_firedProjectiles.empty()) o = f->m_firedProjectiles[number(w[2]) % f->m_firedProjectiles.size()];
        if (o && number_of(o) == 0) o = 0;
        SKIP_IF(!o || !o->queryInterface(IID_IProjectileObject));
        if (op == "lost") g->projectileWasReset(o);
        else if (op == "adopt") g->addProjectileReference(o);
        else g->releaseProjectile(o);
        return;
    }
    if (op == "asks")
    {
        ask("selectable", g->isSelectable());
        ask("left", g->isUnselectable());
        ask("heat", bits(g->getHeat()));
        ask("total", g->getTotalAmmo());
        ask("mags", g->getCurrentNrOfMags());
        ask("most", g->getMaxNrOfMags());
        ask("size", g->getMagSize());
        ask("loaded", g->getAmmoInMag(0));
        ask("second", g->getAmmoInMag(1));
        ask("flags", g->getFlags());
        ask("velocity", bits(g->getVelocity()));
        ask("index", g->getNetworkSafeItemIndex());
        ask("busy", g->busy(false));
        ask("busy", g->busy(true));
        return;
    }
    fprintf(stderr, "line %d: unknown step %s\n", line_number, op.c_str());
    exit(2);
}

static void play(const Words& w)
{
    const string& op = w[0];
    if (op == "new") return;
    if (op == "tick") { WorldPref::mTickCount = flag_word(w[1]); return; }
    if (op == "make")
    {
        IObject* o = objectManager->createObject(templates[number(w[1])], 0, 0);
        made.push_back(o->getObjectId());
        // Two fields start as whatever was in memory. Neither is read before it is set: every draw sets its own seed.
        if (GenericFireArm* g = gun_at(std::to_string(made.size() - 1)))
        {
            if (FireComp* f = static_cast<FireComp*>(g->m_fireComp)) f->m_random.m_seed = 0;
            if (SingleFireComp* c = dynamic_cast<SingleFireComp*>(static_cast<FireComp*>(g->m_fireComp))) c->m_fireLaunchDelayStartedAtTick = 0;
        }
        return;
    }
    if (op == "hang")
    {
        IObject *parent = object_at(w[1]), *child = object_at(w[2]);
        SKIP_IF(!may_hang(parent, child));
        parent->addChild(child);
        if (w.size() > 3) child->setRelativeTransformation(mat_at(w, 3));
        return;
    }
    if (op == "place") { IObject* o = object_at(w[1]); SKIP_IF(!o); o->setAbsoluteTransformation(mat_at(w, 2)); return; }
    if (op == "person")
    {
        make_person(new char[sizeof(Person)], number(w[1]));
        people.back()->name = w[2];
        people.back()->team = number(w[3]);
        who[people.back()] = Who();
        who[people.back()].button = 64;
        who[people.back()].living = true;
        playerManager->addPlayer(reinterpret_cast<world::IPlayer*>(people.back()));
        return;
    }
    if (op == "local") { playerManager->setLocalHumanPlayer(player_at(w[1])); return; }
    if (op == "who")
    {
        Person* p = reinterpret_cast<Person*>(player_at(w[1]));
        SKIP_IF(!p);
        Who& a = who[p];
        a.vehicle = object_at(w[2]); a.soldier = object_at(w[3]); a.camera = object_at(w[4]);
        a.living = w[5] == "1"; a.man_down = w[6] == "1"; a.first_person = w[7] == "1"; a.ping = number(w[8]);
        a.sprinting = w[9] == "1"; a.sprinting_before = w[10] == "1";
        a.outside = w[11] != "-";
        if (a.outside) a.outside_place = mat_at(w, 11);
        return;
    }
    if (op == "button") { Person* p = reinterpret_cast<Person*>(player_at(w[1])); SKIP_IF(!p); who[p].button = number(w[2]); return; }
    if (op == "seat")
    {
        Holder* h = holder(object_at(w[1]));
        SKIP_IF(!h);
        Seat& s = h->seat;
        s.player = player_at(w[2]); s.team = number(w[3]);
        s.weapons[0] = object_at(w[4]); s.weapons[1] = object_at(w[5]);
        s.camera = object_at(w[6]); s.active = w[7] == "1"; s.occupant = object_at(w[8]);
        s.can_fire = w[9] == "1"; s.pose = number(w[10]);
        s.ground = w[11] == "1"; s.was = w[12] == "1"; s.on_object = w[13] == "1";
        s.toggled.clear();
        if (w[14] != "-") for (const string& b : split(w[14], ',')) s.toggled.push_back(number(b));
        s.seats = objects_at(w[15]);
        h->m_byte398 = s.on_object;
        SoldierResponsePhysics* body = reinterpret_cast<SoldierResponsePhysics*>(h->m_responsePhysics);
        body->m_byteFA = s.ground;
        body->m_byteF9 = s.was;
        return;
    }
    if (op == "around")
    {
        around.ground = real(w[1]); around.water = real(w[2]); around.below = object_at(w[3]); around.near = objects_at(w[4]);
        around.fits = w[5] == "1"; around.blocked = w[6] == "1"; around.rope_radius = real(w[7]); around.mesh = w[8] == "1";
        around.touched = objects_at(w[9]);
        for (ObjectTemplate* t : templates)
            if (t->getClassID() == CID_ZiplineTemplate) reinterpret_cast<ZiplineTemplate*>(t)->m_entryRadius = around.rope_radius;
        return;
    }
    if (op == "speed") { IObject* o = object_at(w[1]); SKIP_IF(!o); around.speeds[1000 + o->getObjectId()] = vec_at(w, 2); return; }
    if (op == "flush")
    {
        // A projectile that ends tells its weapon, or the weapon would go on with a charge that is gone.
        for (IObject* o : vector<IObject*>(*objectManager->m_currentDestroyList))
            if (o->queryInterface(IID_IProjectileObject)) for (GenericFireArm* g : guns) if (g) g->projectileWasReset(o);
        objectManager->destroyObjects();
        return;
    }
    if (op == "events") { eventManager->processEvents(real(w[1])); return; }
    if (op == "all") { objectManager->updateObjects(real(w[1]), UpdateFreqencyType(number(w[2])), 3); return; }
    if (op == "kill")
    {
        GenericFireArm* g = gun_at(w[1]);
        SKIP_IF(!g);
        for (GenericFireArm* o : guns)
        {
            if (!o || o == g) continue;
            AmmoComp* a = static_cast<AmmoComp*>(o->m_ammoComp);
            SKIP_IF(o->m_pendingActiveWeapon == static_cast<IObject*>(g) || (a && a->m_linkedWeapon == static_cast<IWeaponObject*>(g)));
        }
        forget_references(g);
        g->destroy(true);
        return;
    }
    GenericFireArm* g = gun_at(w[1]);
    SKIP_IF(!g);
    gun_step(w, g);
}

static string place_text(const IObject* o)
{
    const Vec3& p = const_cast<IObject*>(o)->getAbsolutePosition();
    return spaced(p);
}
static void print_gun(size_t i)
{
    GenericFireArm* g = guns[i];
    world::IPlayer* const input = g->m_blockInputRotBundle ? g->m_blockInputRotBundle->m_inputOwner : 0;
    string s = text("gun %zu %u held=%d blocked=%u:%d other=%u:%d at=%d%d heat=%u,%u,%d type=%d,%d on=%d deploy=%d cool=%d strength=%d seed=%d rest=%u player=%d", i,
        g->getObjectId(), g->m_byte164, g->m_blockInputRotBundle ? id_of(reinterpret_cast<IObject*>(g->m_blockInputRotBundle)) : 0, player_number(input),
        id_of(g->m_alternateDisplayObject), g->m_activeDisplayObject != 0 && g->m_activeDisplayObject == g->m_alternateDisplayObject, g->m_soundComp != g->m_defaultSoundComp && g->m_defaultSoundComp,
        g->m_animationComp != g->m_defaultAnimationComp && g->m_defaultAnimationComp, bits(g->m_heat), bits(g->m_float1A4), g->m_heatSetTick, g->m_itemType, g->m_networkSafeItemIndex,
        g->m_itemEnabled, g->m_deployDoneTick, g->m_lastCoolTick, g->m_showHudIcon, g->m_dword1C4, bits(g->m_float1C8), player_number(g->m_player.get()));
    s += text(" sync=%d,%u,%d,%d,%d,%d,%u,%u next=%d buttons=%d%d%d alone=%d enabled=%d rope=%d guesses=", g->m_byte1D4, g->m_acceptStateSyncAtTick,
        g->m_syncedAmmoInMag, int(g->m_syncedFireRate), g->m_syncedCurrentNrOfMags, g->m_syncedCamera, g->m_syncedFlags, bits(g->m_syncedHeat),
        g->m_pendingActiveWeapon ? place_of(g->m_pendingActiveWeapon) : -1, g->m_fireButtons[0].m_count, g->m_fireButtons[1].m_count, g->m_fireButtons[2].m_count,
        g->m_byte208, g->m_enableTick, g->m_byte210);
    for (const WeakPtr<IObject>& p : g->m_projectiles) s += text("%u,", id_of(p.get()));
    out.push_back(s);

    if (FireComp* f = static_cast<FireComp*>(g->m_fireComp))
    {
        s = text("fire %d,%d,%d ticks=%u,%u,%u,%u,%u,%u count=%u,%d,%d,%d,%d flags=%d%d%d%d start=%u seed=%u origin=%s within=%s launched=", int(f->getFireState()), int(f->m_fireRate), int(f->m_allowEffects),
            unsigned(f->m_fireAtTick), unsigned(f->m_reloadAtTick), unsigned(f->m_signalCompleteAtTick), unsigned(f->m_fireButtonLastHeldAtTick), unsigned(f->m_altFireButtonLastHeldAtTick), unsigned(f->m_currentProjectile),
            unsigned(f->m_sequenceNumber), int(f->m_maxShots), int(f->m_cachedMagazineCount), int(f->m_postReloadState), int(f->m_dummyShotsFired),
            f->m_fireStartDelay, f->m_fireLaunchDelayPending, f->m_signalFire, f->m_signalComplete, unsigned(f->m_fireStartDelayTicks), unsigned(f->m_random.m_seed), show(f->m_projectileOrigin).c_str(),
            show(f->m_lockedCameraTransform).c_str());
        for (const WeakPtr<IObject>& p : f->m_projectiles) s += text("%u,", id_of(p.get()));
        s += " fired=";
        for (IObject* p : f->m_firedProjectiles) s += text("%u,", number_of(p));
        out.push_back(s);
        if (SingleFireComp* c = dynamic_cast<SingleFireComp*>(f))
        {
            s = text("single %u %d %u %d%d%d %d %d %s %u", unsigned(c->m_fireCompleteAtTick), c->m_waitingForFireLaunchDelay, unsigned(c->m_fireLaunchDelayStartedAtTick), c->m_enabledTimeEventActions[0],
                     c->m_enabledTimeEventActions[1], c->m_enabledTimeEventActions[2], c->m_requestingFire, c->m_dropWeaponFxPending, spaced(c->m_dropWeaponFxPosition).c_str(), unsigned(c->m_dropWeaponFxAtTick));
            if (SpawnObjectFireComp* o = dynamic_cast<SpawnObjectFireComp*>(f)) s += text(" %d%d", o->m_tryCollisionMesh, o->m_collisionMesh != 0);
            out.push_back(s);
        }
        if (ThrownFireComp* c = dynamic_cast<ThrownFireComp*>(f))
            out.push_back(text("thrown %u %u %u %u %d%d%d %u", unsigned(c->m_fireCompleteAtTick), bits(c->m_fireStrength), unsigned(c->m_pullbackStartedAtTick), unsigned(c->m_launchDelayStartedAtTick),
                               c->m_requestingFire, c->m_pendingFireStop, c->m_reloading, unsigned(c->m_reloadStartedAtTick)));
        if (ExplosivesFireComp* c = dynamic_cast<ExplosivesFireComp*>(f))
        {
            s = text("charge %u %d %u %d %d %u %d %u %u %d %u %d %u planted=", unsigned(c->m_fireCompleteAtTick), c->m_waitingForFireLaunchDelay, unsigned(c->m_fireLaunchDelayStartedAtTick), int(c->m_weaponState), int(c->m_pendingWeaponState),
                     unsigned(c->m_toggleCompleteAtTick), c->m_switchToDetonatorAfterFire, unsigned(c->m_lastBusyAtTick), unsigned(c->m_triggerChargesAtTick), c->m_triggerChargesPending, id_of(c->m_alternateObject),
                     c->m_reloading, unsigned(c->m_explosivesReloadAtTick));
            for (IObject* p : c->m_plantedProjectiles) s += text("%u,", number_of(p));
            out.push_back(s);
        }
        if (MultiFireComp* c = dynamic_cast<MultiFireComp*>(f))
        {
            s = text("multi %u %d %d barrels=", unsigned(c->m_fireCompleteAtTick), c->m_pendingBarrel, c->m_currentBarrel);
            for (size_t k = 0; k < c->m_barrels.size(); ++k) s += text("%u:%d:%u,", id_of(c->m_barrels[k]), int(c->m_barrelWaiting[k]), unsigned(c->m_barrelFireAtTicks[k]));
            out.push_back(s);
        }
        if (LPFireComp* c = dynamic_cast<LPFireComp*>(f))
            out.push_back(text("laser %u %d %s %s", unsigned(c->m_radioMessageStartedAtTick), c->m_radioMessagePending, spaced(c->m_startPosition).c_str(), spaced(c->m_endPosition).c_str()));
    }
    if (AmmoComp* a = static_cast<AmmoComp*>(g->m_ammoComp))
    {
        s = "ammo";
        for (int rounds : a->m_magazines) s += text(" %d", rounds);
        s += text(" ; %u %u %u %u %u %u %u %d %d %d %d%d%d%d%d", a->m_acceptFireAtTick, a->m_changeMagAtTick, a->m_reloadDoneAtTick, a->m_lastFireTick, a->m_autoReloadStartTick,
                  a->m_lastRefillTick, bits(a->m_refillCarry), a->m_reloadStepsLeft, a->m_reloadStepsTotal, int(a->m_reloadState), int(a->m_magSwapped), int(a->m_outOfAmmoNotified),
                  int(a->m_signalReloadComplete), int(a->m_signalReload), int(a->m_autoReloadPending));
        out.push_back(s);
    }
}
static void print_all()
{
    for (const auto& o : objectManager->m_allRegisteredObjects)
        out.push_back(text("o %u %s %u %u %s", o.first, o.second->getTemplate()->getName().c_str(), flags_of(o.second), id_of(o.second->m_parent), place_text(o.second).c_str()));
    for (size_t i = 0; i < guns.size(); ++i) if (guns[i]) print_gun(i);
    string s = "buttons";
    for (const Person* p : people) s += text(" %d", who[p].button);
    out.push_back(s);
}

int main(int argc, char** argv)
{
    char program[] = "firing", mode[] = "no-pool", nothing_to_play[] = "/dev/null";
    char* args[] = {program, mode, nothing_to_play};
    play_objects(3, args);
    extend_person_table();
    // The game stops at an error, such as a shot from an empty magazine. Here it goes on, to see what it does next.
    dice::hfe::debugOn[DebugTypeError] = false;
    static Table game_table, ground_table, mesh_manager, triggers;
    game_table.on(&IGame::queryInterface, +[](void* s, unsigned iid) { return iid == IID_IGameClient ? s : 0; })
        .on(static_cast<bool (IGame::*)(IObject*)>(&IGame::destroyObject), +[](void*, IObject* o) { objectManager->destroyObject(o); return true; })
        .on(&IGame::radioMessage, +[](void*, int, const string& what) { note("radio " + what + " ", 0); return true; });
    game = as<IGame>(stand_in(game_table));
    ground_table.on(static_cast<TerrainContactHeight (IHeightmapCluster::*)(float, float) const>(&IHeightmapCluster::getHeightInWorldCoords), +[](void*, float, float) { return around.ground; })
        .on(static_cast<TerrainContactHeight (IHeightmapCluster::*)(const Vec3&) const>(&IHeightmapCluster::getHeightInWorldCoords), +[](void*, const Vec3&) { return around.ground; })
        .on(static_cast<float (IHeightmapCluster::*)(float, float) const>(&IHeightmapCluster::getWaterLevelInWorldCoords), +[](void*, float, float) { return around.water; });
    heightmapCluster = as<IBase>(stand_in(ground_table));
    mesh_manager.on(&ICollisionManager::getCollisionMeshPart, +[](void*, const string&, int) { static Table t; return around.mesh ? stand_in(t) : 0; });
    collisionManager = as<ICollisionManager>(stand_in(mesh_manager));
    triggerManager = as<TriggerManager>(stand_in(triggers));

    std::ifstream script(argv[1]);
    string line;
    line_number = 0;
    while (std::getline(script, line))
    {
        ++line_number;
        const Words w = split(line, ' ');
        if (w[0] == "new") start_firing();
        if (w[0] == "kind" || w[0] == "set" || w[0] == "part" || w[0] == "other" || w[0] == "child") { declare_firing(w); continue; }
        out.push_back("> " + line);
        play(w);
        print_all();
        for (const string& s : out) { fputs(s.c_str(), stdout); fputc('\n', stdout); }
        out.clear();
    }
    return argc != 2;
}
