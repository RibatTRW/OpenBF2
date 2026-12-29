// Plays a script of steps against the game's own GenericProjectile, GenericProjectileTemplate,
// GenericProjectileNetworkable, PointPhysicsNode, RotationalPointPhysicsNode and PhysicsNodeManager, and prints what
// they called and every field after every step. checks/programs/check_projectiles plays the same script in Blood and
// must print the same.
//
// Usage: projectiles <pool|no-pool> <script>
//
// The seven components of a projectile, its geometry, the weapon, the seat, the camera and the player are stand-ins: a
// table of functions that do nothing but for the slots set below.
#include <cmath>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <unistd.h>

#include "AI/AIDLL/AI/Main/CommonSingletonServer.h"
#include "Core/ClassManager.h"
#include "Core/EventManager.h"
#include "Core/Ids.h"
#include "Core/Random.h"
#include "Core/SettingsRepostitory.h"
#include "Core/System.h"
#include "Game/IGame.h"
#include "Game/IGameLogic.h"
#include "Game/SingletonServer.h"
#include "Game/Objects/Base/Bundle.h"
#include "Game/Objects/Base/BundleTemplate.h"
#include "Game/Objects/Fx/EffectBundleTemplate.h"
#include "Game/Objects/Game/PlayerControlObject.h"
#include "Game/Objects/ICameraObject.h"
#include "Game/Objects/IObjectTemplateComponent.h"
#include "Game/Objects/IPlayer.h"
#include "Game/Objects/IWeaponObject.h"
#include "Game/Objects/Networkables/Networkables.h"
#include "Game/Objects/ObjectLayoutAccess.h"
#include "Game/Objects/Projectiles/GenericProjectile.h"
#include "Game/Objects/Projectiles/GenericProjectileTemplate.h"
#include "Geom/GeometryTemplateManager.h"
#include "Geom/IGeometryTemplate.h"
#include "Geom/IScaleable.h"
#include "Geom/NativeGeometrySlots.h"
#include "IO/Network/NetworkManager.h"
#include "IO/Network/NetworkStats.h"
#include "IO/Network/NetworkableInfo.h"
#include "Physics/BasicPhysicsSystem.h"
#include "Physics/CollisionManager.h"
#include "Physics/ICollisionMesh.h"
#include "Physics/LatencyCompensation.h"
#include "Physics/Material.h"
#include "Physics/MaterialManager.h"
#include "Physics/PhysicsNodeManager.h"
#include "Physics/ResponsePhysicsManager.h"
#include "Physics/RotationalPointPhysicsNode.h"
#include "RendMisc/IRenderView.h"
#include "RendMisc/IRenderer.h"
#include "Scene/Object/ObjectManager.h"
#include "Scene/Object/ObjectTypes/Base/ObjectTemplateManager.h"

using namespace dice::hfe;
using namespace dice::hfe::world;
using std::string;
using std::vector;
typedef object_detail::LayoutAccess L;

namespace dice { namespace hfe {
extern ClassManager* classManager;
extern SettingsRepostitory* settings;
extern IGame* game;
extern IGameLogic* gameLogic;
extern System* g_system;
extern IBase* g_geometryTemplateManager;
IBase* g_renderer;
IBase* g_geometryTemplateManager;
int g_debugMissiles;
INametagManager* SingletonServer::m_iNametagManager;
// The client has no bots.
void* ai::CommonSingletonServer::m_iBFCollisionHandler;
bool isDedicated() { return false; }
namespace io {
extern IBase* networkableInfoManager;
RegistredNetworkStats::RegistredNetworkStats(const string& name, const Vec3& colour) : m_name(name), m_writeBits(0), m_readBits(0), m_colour(colour) {}
}
namespace WorldPref { extern double mWorldTime; }
namespace world {
extern PhysicsNodeManager* physicsNodeManager;
extern ResponsePhysicsManager* responsePhysicsManager;
extern IBase* materialManager;
extern IBase* basicPhysicsSystem;
bool LatencyCompensation::m_isEnabled;
}
} }

// The C++ calls the logarithm of floats of its library, which is not the same on every machine. Blood has a rounded one.
extern "C" float logf(float x) noexcept { return float(std::log(double(x))); }

// What is printed.

static vector<string> out;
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
static uint32_t bits(float f) { uint32_t n; memcpy(&n, &f, 4); return n; }
static float from_bits(const string& s) { uint32_t n = strtoul(s.c_str(), 0, 10); float f; memcpy(&f, &n, 4); return f; }
static string show(const Vec3& v) { return text("%u,%u,%u", bits(v.x), bits(v.y), bits(v.z)); }
static string show(const Mat4& t)
{
    string s;
    for (int row = 0; row < 4; ++row)
        for (int col = 0; col < 3; ++col) s += text(s.empty() ? "%u" : ",%u", bits(t.m[row * 4 + col]));
    return s;
}
static unsigned number_of(const IObject* object)
{
    if (object && objectManager)
        for (const auto& o : objectManager->m_allRegisteredObjects) if (o.second == object) return o.first;
    return 0;
}
static void note(const string& what, const IObject* object) { out.push_back(what + " " + std::to_string(number_of(object))); }

// Stand-ins.

// Answers 0, whether the caller waits for a whole number or for a float.
extern "C" __attribute__((naked)) void nothing() { asm("xorl %eax, %eax; xorps %xmm0, %xmm0; ret"); }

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
struct Answers { bool has, updates, yes, state; int number; float wait; WeakPtr<IObject> target; };
struct StandIn { void** table; IObject* object; Answers answers; float radius; void* control; };
static StandIn* stand_in(Table& table, IObject* object = 0) { return new StandIn{table.slots, object}; }
template <class T> static T* as(StandIn* s) { return reinterpret_cast<T*>(s); }

template <class C> static Table component()
{
    Table t;
    t.on(&C::hasUpdate, +[](StandIn* s) { return s->answers.updates; });
    return t;
}
template <class C> static void part_calls(Table& t, const char* update, const char* on)
{
    static const char *updated = update, *activated = on;
    t.on(&C::updateComponent, +[](StandIn* s, float dt, unsigned) { note(text("%s %u", updated, bits(dt)), s->object); })
        .on(&C::activate, +[](StandIn* s) { note(activated, s->object); });
}
static Table* part_tables()
{
    static Table t[7];
    static bool ready;
    if (ready) return t;
    ready = true;
    typedef IProjectileCollisionComp C;
    typedef IProjectileDetonationComp D;
    t[0] = component<C>();
    part_calls<C>(t[0], "collision update", "collision on");
    t[0].on(&C::resetProjectile, +[](StandIn* s, bool kept) { note(text("collision reset %s", kept ? "true" : "false"), s->object); })
        .on(&C::handleCollision, +[](StandIn* s, IObject* other, const Vec3& speed, const Vec3& normal, const Vec3& offset,
                                     int number, int material, int own, CollisionFaceInfo*, CollisionFaceInfo*) {
            note(text("collision hit %u ", number_of(other)) + show(speed) + " " + show(normal) + " " + show(offset)
                     + text(" %d %d %d", number, material, own), s->object);
            return s->answers.yes;
        })
        .on(&C::getDefaultCollisionType, +[](StandIn* s, int) { return s->answers.number; })
        .on(&C::getIsBouncing, +[](StandIn* s) { return s->answers.state; });
    t[1] = component<D>();
    part_calls<D>(t[1], "detonation update", "detonation on");
    t[1].on(&D::detonate, +[](StandIn* s, IObject* target, int material, Vec3 place, unsigned tick, Vec3 normal, CollisionFaceInfo*) {
            note(text("detonation goes %u %d ", number_of(target), material) + show(place) + text(" %d ", int(tick)) + show(normal), s->object);
        })
        .on(&D::setTargetObject, +[](StandIn* s, IObject* o) { note(text("detonation target %u", number_of(o)), s->object); })
        .on(&D::getDetonate, +[](StandIn* s) { return s->answers.state; })
        .on(&D::getTimeUntilCanDetonate, +[](StandIn* s) { return s->answers.wait; });
    typedef IProjectileSeekComp S;
    t[2] = component<S>();
    part_calls<S>(t[2], "seek update", "seek on");
    t[2].on(&S::getTargetObject, +[](StandIn* s) { return s->answers.target.get(); })
        .on(&S::getTrackingDelayTick, +[](StandIn* s) { return s->answers.number; });
    typedef IProjectileFollowComp F;
    t[3] = component<F>();
    part_calls<F>(t[3], "follow update", "follow on");
    t[3].on(&F::setTargetObject, +[](StandIn* s, IObject* o) { note(text("follow target %u", number_of(o)), s->object); })
        .on(&F::setDelayTick, +[](StandIn* s, unsigned tick) { note(text("follow from %u", tick), s->object); });
    t[4] = component<IProjectileRicochetComp>();
    t[4].on(&IProjectileRicochetComp::ricochet, +[](StandIn* s, const Vec3& offset, const Vec3& speed, const Vec3& normal, float kept,
                                                    float full, float life, float& launched, Vec3& start, float& damage) {
        note("ricochet " + show(offset) + " " + show(speed) + " " + show(normal) + text(" %u %u %u %u ", bits(kept), bits(full), bits(life), bits(launched))
                 + show(start) + text(" %u", bits(damage)), s->object);
        return s->answers.yes;
    });
    t[5] = component<IProjectilePenetrateComp>();
    t[5].on(&IProjectilePenetrateComp::penetrate, +[](StandIn* s, IObject* target, const Vec3& offset, int own, int material, float kept,
                                                      float full, float life, float& launched, Vec3& start, float& damage) {
        note(text("pierce %u ", number_of(target)) + show(offset) + text(" %d %d %u %u %u %u ", own, material, bits(kept), bits(full), bits(life), bits(launched))
                 + show(start) + text(" %u", bits(damage)), s->object);
        return s->answers.yes;
    });
    typedef IProjectileSoundComp N;
    t[6] = component<N>();
    part_calls<N>(t[6], "sound update", "sound on");
    t[6].on(&N::initSoundComp, +[](StandIn* s, const SimpleObjectTemplate*) { note("sound init", s->object); })
        .on(&N::reset, +[](StandIn* s) { note("sound reset", s->object); });
    return t;
}
static const unsigned part_ids[7] = {IID_IProjectileCollisionComp, IID_IProjectileDetonationComp, IID_IProjectileSeekComp, IID_IProjectileFollowComp,
                                     IID_IProjectileRicochetComp, IID_IProjectilePenetrateComp, IID_IProjectileSoundComp};
static const char* const part_names[7] = {"collision", "detonation", "seek", "follow", "ricochet", "pierce", "sound"};
static int part_named(const string& name) { for (int i = 0; i < 7; ++i) if (name == part_names[i]) return i; abort(); }

// A geometry knows its template and can be scaled. Its two tables are found by the number of the slot, as the game does.
struct Geometry { void** table; void* of; };
static unsigned holder_of(const void* geometry)
{
    for (const auto& o : objectManager->m_allRegisteredObjects) if (o.second->m_geometry == geometry) return o.first;
    return 0;
}
static Table& geometry_table()
{
    static Table scale, t;
    scale.on(&geom::IScaleable::setScale, +[](Geometry* s, const Vec3& v) { out.push_back("scale " + show(v) + text(" %u", holder_of(s->of))); });
    t.on(&IBase::queryInterface, +[](Geometry* s, unsigned iid) -> void* {
        if (iid == geom::IID_IGeometry) return s;
        return iid == geom::IID_IScaleable ? new Geometry{scale.slots, s} : 0;
    });
    t.slots[geom::native_geometry::slot(0x38, 0x3C)] = reinterpret_cast<void*>(+[](Geometry* s) { return s->of; });
    return t;
}
static Table& tracer_geometry_table()
{
    static Table t;
    t.on(&geom::IGeometryTemplate::createInstance, +[](void* s) -> void* { return new Geometry{geometry_table().slots, s}; });
    return t;
}

static Table& camera_table() { static Table t; return t; }
static Table& weapon_table()
{
    static Table t;
    t.on(&IWeaponObject::projectileWasReset, +[](StandIn* s, IObject* o) { note(text("weapon %u forgets", number_of(s->object)), o); });
    return t;
}
static Table& seat_table()
{
    static Table t;
    typedef IPlayerControlObject P;
    t.on(&P::getActiveCamera, +[](StandIn* s) { return s; })
        .on(&P::addExternalCamera, +[](StandIn* s, StandIn* camera) { note(text("seat %u watches", number_of(s->object)), camera->object); })
        .on(&P::removeExternalCamera, +[](StandIn* s, StandIn* camera) { note(text("seat %u leaves", number_of(s->object)), camera->object); });
    return t;
}
static Table& mesh_table()
{
    static Table t;
    t.on(&ICollisionMesh::reset, +[](StandIn* s) { out.push_back(text("mesh reset %u", s->object->getObjectId())); });
    t.on(&ICollisionMesh::queryInterface, +[](StandIn* s, unsigned iid) -> void* { return iid == IID_ICollisionMesh ? s : 0; })
        .on(&ICollisionMesh::getMaxBoundingRadius, +[](StandIn* s) { return s->radius; });
    return t;
}
static StandIn* player_one()
{
    static Table t;
    static StandIn* player = stand_in(t);
    t.on(&IPlayer::getWeakPtr, +[](StandIn* s) {
        WeakPtr<IPlayer> weak;
        if (!s->control) s->control = new WeakPtr<IPlayer>::Ctrl{1, as<IPlayer>(s)};
        weak.m_ctrl = static_cast<WeakPtr<IPlayer>::Ctrl*>(s->control);
        ++weak.m_ctrl->refCount;
        return weak;
    });
    return player;
}

struct Part : IObjectComponent
{
    unsigned id; bool updates; IObject* object;
    Part(unsigned id, bool updates) : id(id), updates(updates), object(0) {}
    void addRef() {}
    int getRef() { return 1; }
    int release() { return 1; }
    void* queryInterface(unsigned iid) const { return iid == IID_IObjectComponent || iid == id ? const_cast<Part*>(this) : 0; }
    unsigned getInterfaceID() const { return id; }
    void init(IObject* o) { note(text("init %u", id), o); }
    void destroy() { note(text("destroy %u", id), object); }
    void setObject(IObject* o) { object = o; }
    IObject* getObject() const { return object; }
    bool hasUpdate() const { return updates; }
    void handleUpdate(float dt) { note(text("update %u %u", id, bits(dt)), object); }
    void handleMessage(TemplateMessage m, world::IPlayer*, bool) { note(text("message %u %d", id, int(m)), object); }
};
struct PartTemplate : IObjectTemplateComponent
{
    unsigned id; bool updates;
    PartTemplate(unsigned id, bool updates) : id(id), updates(updates) {}
    void addRef() {}
    int getRef() { return 1; }
    int release() { return 1; }
    void* queryInterface(unsigned iid) const { return iid == IID_IObjectTemplateComponent ? const_cast<PartTemplate*>(this) : 0; }
    unsigned getClassID() const { return id; }
    unsigned getInterfaceID() { return id; }
    IObjectComponent* createComponent() { return new Part(id, updates); }
    void objectCreated(IObject* o) { note(text("made with %u", id), o); }
    void objectDestroyed(IObject* o) { out.push_back(text("gone with %u %u", id, o->getObjectId())); }
    void setTemplate(IObjectTemplate*) {}
    void* queryImplementation(unsigned) { return 0; }
};

// Test classes: the game's own, with what the script asks for.

static const struct { const char* name; unsigned id; } classes[] = {
    {"Bundle", CID_BundleTemplate}, {"GenericFireArm", CID_GenericFireArmTemplate}, {"Camera", CID_CameraTemplate},
    {"PlayerControlObject", CID_PlayerControlObjectTemplate}, {"Soldier", CID_SoldierTemplate}, {"EffectBundle", CID_EffectBundleTemplate}};
static unsigned class_id(const string& name)
{
    for (const auto& c : classes) if (name == c.name) return c.id;
    abort();
}
// A deleted object keeps its memory, so that a pointer that is left over can be told from a new object. New memory is
// empty, because the game leaves some fields without a first value.
struct Kept
{
    static void* operator new(size_t size) { return calloc(1, size); }
    static void operator delete(void*) {}
};
struct TestedBundle : Bundle
{
    using Bundle::Bundle;
    static void* operator new(size_t size) { return Kept::operator new(size); }
    static void operator delete(void*) {}
    unsigned getClassID() const { return this->getTemplate()->getClassID(); }
    void* queryInterface(unsigned iid) const
    {
        IObject* const self = const_cast<TestedBundle*>(this);
        const unsigned id = this->getTemplate()->getClassID();
        if (iid == IID_IWeaponObject) return id == CID_GenericFireArmTemplate ? stand_in(weapon_table(), self) : 0;
        if (iid == IID_IPlayerControlObject) return id == CID_PlayerControlObjectTemplate || id == CID_SoldierTemplate ? stand_in(seat_table(), self) : 0;
        if (iid == IID_ICameraObject) return id == CID_CameraTemplate ? stand_in(camera_table(), self) : 0;
        return Bundle::queryInterface(iid);
    }
};
template <class Base> struct TestedTemplate : Base
{
    unsigned id;
    void addRef() {}
    int release() { return 1; }
    unsigned getClassID() const { return id; }
    IObject* createObject() const { return new TestedBundle(this); }
    void setPhysicsNodeComponent(IObject*) const {}
    void setResponsePhysicsComponent(IObject*) const {}
    void addDriverDecals(IObject*) const {}
};
struct ShotTemplate : GenericProjectileTemplate
{
    Answers parts[7];
    bool has_geometry;
    float mesh;
    void addRef() {}
    int release() { return 1; }
    IObject* createObject() const;
    void setResponsePhysicsComponent(IObject* o) const
    {
        if (mesh < 0) return;
        StandIn* const m = stand_in(mesh_table(), o);
        m->radius = mesh;
        o->setComponent(IID_ICollisionMesh, as<IBase>(m));
    }
    void addDriverDecals(IObject*) const {}
};
struct Shot : GenericProjectile
{
    StandIn* parts[7];
    explicit Shot(const ShotTemplate* t) : GenericProjectile(t)
    {
        memset(parts, 0, sizeof parts);
        if (t->has_geometry) setComponent(geom::IID_IGeometry, reinterpret_cast<IBase*>(new Geometry{geometry_table().slots, const_cast<ShotTemplate*>(t)}));
    }
    static void* operator new(size_t size) { return Kept::operator new(size); }
    static void operator delete(void*) {}
    const ShotTemplate* of() const { return static_cast<const ShotTemplate*>(m_template); }
    IBase* queryComponent(unsigned id, unsigned iid)
    {
        for (int i = 0; i < 7; ++i)
        {
            if (part_ids[i] != id) continue;
            if (!of()->parts[i].has) return 0;
            parts[i] = stand_in(part_tables()[i], this);
            parts[i]->answers = of()->parts[i];
            return as<IBase>(parts[i]);
        }
        return GenericProjectile::queryComponent(id, iid);
    }
};
IObject* ShotTemplate::createObject() const { return new Shot(this); }

static vector<ObjectTemplate*> templates;
static IObjectTemplate* find_template(void*, const string& name)
{
    for (ObjectTemplate* t : templates) if (!strcasecmp(t->m_templateName.c_str(), name.c_str())) return t;
    return 0;
}
static double exact_time;

// Reading a script.

typedef vector<string> Words;
static Words split(const string& s, char at)
{
    Words w;
    std::stringstream in(s);
    string word;
    while (std::getline(in, word, at)) w.push_back(word);
    return w;
}
static int number(const string& s) { return int(strtoll(s.c_str(), 0, 10)); }
static unsigned flag_word(const string& s) { return unsigned(strtoull(s.c_str(), 0, 10)); }
static Vec3 vec_at(const Words& w, size_t i) { Vec3 v = {from_bits(w[i]), from_bits(w[i + 1]), from_bits(w[i + 2])}; return v; }
static Mat4 mat_at(const Words& w, size_t i)
{
    Mat4 t = Mat4::getIdentity();
    for (int k = 0; k < 12; ++k) t.m[k / 3 * 4 + k % 3] = from_bits(w[i + k]);
    return t;
}
static vector<Shot*> shots()
{
    vector<Shot*> v;
    for (const auto& o : objectManager->m_allRegisteredObjects) if (Shot* s = dynamic_cast<Shot*>(o.second)) v.push_back(s);
    return v;
}
static IObject* pick(const string& s)
{
    const auto& all = objectManager->m_allRegisteredObjects;
    if (s == "-" || all.empty()) return 0;
    auto it = all.begin();
    std::advance(it, number(s) % all.size());
    return it->second;
}
static bool pooled(IObject* o) { return (o->m_flags & 0x20) != 0; }
// A projectile keeps a bare pointer to its trail: only the projectile itself may delete it.
static bool holds_a_trail(IObject* above)
{
    for (Shot* s : shots())
        for (IObject* o = s->m_trailEffectObject; o; o = o->m_parent) if (o == above) return true;
    return false;
}
static PointPhysicsNode* node_of(Shot* s) { return static_cast<PointPhysicsNode*>(static_cast<IPhysicsNode*>(L::physicsNode(s))); }

// The words of a property as the console reads them.
static void property(ShotTemplate* t, const string& name, const string& word)
{
    std::istringstream in(word);
    float f = 0;
    int n = 0;
    bool b = false;
#define FLOAT(NAME, FIELD) if (name == NAME) { in >> f; t->FIELD = f; return; }
#define WHOLE(NAME, FIELD) if (name == NAME) { in >> n; t->FIELD = n; return; }
#define YES(NAME, FIELD) if (name == NAME) { in >> b; t->FIELD = b; return; }
    FLOAT("mass", m_mass) FLOAT("drag", m_drag) FLOAT("gravitymodifier", m_gravityModifier) WHOLE("othercollisionlod", m_otherCollisionLod)
    WHOLE("material", m_material) YES("hasontimeeffect", m_hasOnTimeEffect) YES("invisible", m_invisible) FLOAT("mindamage", m_minDamage)
    FLOAT("damage", m_projectileDamage) FLOAT("disttostartlosedamage", m_distToStartLoseDamage) FLOAT("disttomindamage", m_distToMinDamage)
    FLOAT("timetoremovetk", m_timeToRemoveTK) YES("addtoprojectilelist", m_addToProjectileList)
    YES("detonateafterprojectilestopped", m_detonateAfterProjectileStopped)
    FLOAT("detonateafterprojectilestoppedminspeed", m_detonateAfterProjectileStoppedMinSpeed)
    FLOAT("tracerscaler", m_tracerScaler) FLOAT("maxtracerscaler", m_maxTracerScaler) FLOAT("mintracerscaler", m_minTracerScaler)
    FLOAT("tracersizemodifier", m_tracerSizeModifier) FLOAT("tracerconvergedistance", m_tracerConvergeDistance) FLOAT("startdelay", m_field1D4)
    YES("visibleon3dmap", m_byte1FA) FLOAT("acceleration", m_field1EC) FLOAT("maxspeed", m_field1F0) YES("useprojectilecamera", m_useProjectileCamera)
    if (name == "armingdelay") { in >> f; t->setArmingDelay(f); return; }
    if (name == "tracertemplate") { t->setTracerTemplateName(word); return; }
    if (name == "traileffecttemplate") { t->m_string208 = word; return; }
    if (name == "timetolive") { in >> t->m_timeToLive; return; }
    if (name == "physicstype")
    {
        t->m_physicsType = word == "Point" ? 1 : word == "RotationalPoint" ? 2 : 0;
        return;
    }
    fprintf(stderr, "line %d: unknown property %s\n", line_number, name.c_str());
    exit(2);
}

static void declare(const Words& w)
{
    if (w[0] == "material") { static_cast<MaterialManager*>(materialManager)->createMaterial(w[1])->setHasWaterPhysics(w[2] == "1"); return; }
    ShotTemplate* const shot = templates.empty() ? 0 : dynamic_cast<ShotTemplate*>(templates.back());
    if (w[0] == "template")
    {
        BundleTemplate* t;
        if (w[1] == "GenericProjectile")
        {
            ShotTemplate* p = new ShotTemplate;
            memset(p->parts, 0, sizeof p->parts);
            p->has_geometry = w[5] == "1";
            p->mesh = w[6] == "-" ? -1 : from_bits(w[6]);
            p->setNetworkableInfo(w[7] == "1" ? "ShotInfo" : "");
            t = p;
        }
        else if (w[1] == "EffectBundle") { auto* p = new TestedTemplate<EffectBundleTemplate>; p->id = class_id(w[1]); t = p; }
        else { auto* p = new TestedTemplate<BundleTemplate>; p->id = class_id(w[1]); t = p; }
        t->m_templateName = w[2];
        t->m_flags = flag_word(w[3]);
        t->m_physicsFlags = number(w[4]);
        templates.push_back(t);
        t->m_templateId = templates.size();
        return;
    }
    if (w[0] == "prop") { property(shot, w[1], w[2]); return; }
    if (w[0] == "air") { shot->m_string20C = w[1]; return; }
    if (w[0] == "wet") { shot->m_field204 = from_bits(w[1]); return; }
    if (w[0] == "draw") { std::istringstream in(w[1]); in >> static_cast<EffectBundleTemplate*>(templates.back())->m_dist2E0; return; }
    if (w[0] == "slot")
    {
        shot->parts[part_named(w[1])] = Answers{true, w[2] == "1", w[3] == "1", w[4] == "1", number(w[5]), from_bits(w[6]), {}};
        return;
    }
    if (w[0] == "tpart") { PartTemplate* p = new PartTemplate(flag_word(w[1]), w[2] == "1"); templates.back()->setComponent(p->id, p); return; }
    BundleTemplate* b = static_cast<BundleTemplate*>(templates.back());
    b->addTemplate(w[1]);
    b->setInputId(number(w[2]), BundleTemplate::mActiveMemberId);
    b->setTransformation(mat_at(w, 3), BundleTemplate::mActiveMemberId);
}

// The clocks move and everything has its turn, in the order of the client: updates, bodies, messages, deletions, pictures.
static void pass(const Words& w)
{
    WorldPref::mTickCount = flag_word(w[1]);
    WorldPref::mWorldTime = strtod(w[2].c_str(), 0);
    exact_time = strtod(w[3].c_str(), 0);
    const float dt = from_bits(w[4]);
    objectManager->updateObjects(dt, UpdateFreqencyType(0), 0);
    physicsNodeManager->update(dt, 0, 0);
    physicsNodeManager->postFrameUpdate();
    eventManager->processEvents(dt);
    objectManager->destroyObjects();
    for (Shot* s : shots()) if (!pooled(s)) s->handleVisualUpdate(dt, 0);
}

static Shot* make(ObjectTemplate* t, bool guess, const Words& w, size_t at)
{
    Shot* const s = static_cast<Shot*>(t->createObject());
    s->setLocalPredict(guess);
    s->setAbsoluteTransformation(mat_at(w, at));
    s->init();
    if (PointPhysicsNode* n = node_of(s))
    {
        n->setPositionalSpeed(vec_at(w, at + 12));
        n->setIsAwake();
    }
    return s;
}

// One shot from its launch until it is over: a flat ground of stripes of materials, on which it bounces or ends.
static void shoot(const Words& w)
{
    ShotTemplate* const t = static_cast<ShotTemplate*>(templates[number(w[1])]);
    Shot* s = make(t, false, w, 5);
    const float ground = from_bits(w[2]), keeps = from_bits(w[3]);
    const int bounces = number(w[4]);
    const unsigned self = s->getObjectId();
    s->activate();
    s->initOnLaunch();
    int hits = 0;
    for (int tick = 0; tick < 240; ++tick)
    {
        if (number_of(s) != self) { out.push_back(text("over after %d", tick)); return; }
        const Vec3 p = s->getAbsolutePosition();
        const Vec3 v = node_of(s)->getPositionalSpeed();
        out.push_back(text("%d ", tick) + show(p) + " " + show(v));
        if (p.y < ground && !s->m_byte181)
        {
            const int material = int(std::floor(p.x / 40.0f)) & 3;
            const Vec3 up = {0, 1, 0}, offset = {0, ground - p.y, 0};
            s->handleCollision(0, v, up, offset, 0, material, 0, 0);
            ++hits;
            if (hits > bounces) { s->handleMessage(TemplateMessage(31), 0, false); out.push_back(text("ends on %d ", s->m_dword1C4) + show(s->m_vec1D8)); }
            else
            {
                s->setAbsolutePosition(Vec3{p.x, ground, p.z});
                node_of(s)->setPositionalSpeed(Vec3{v.x * keeps, -v.y * keeps, v.z * keeps});
            }
        }
        Words clock = {"", std::to_string(WorldPref::mTickCount + 1), text("%.17g", WorldPref::mWorldTime + 1.0 / 30), text("%.17g", exact_time + 1.0 / 30), std::to_string(bits(1.0f / 30))};
        pass(clock);
    }
    if (number_of(s) != self) { out.push_back("over at the end"); return; }
    out.push_back("flies on");
    objectManager->destroyObject(s);
}

static void run(const Words& w)
{
    const string& op = w[0];
#define SKIP_IF(x) if (x) { out.push_back("skip"); return; }
    if (op == "new") return;
    if (op == "pass") { pass(w); return; }
    if (op == "shoot") { shoot(w); return; }
    if (op == "make")
    {
        ObjectTemplate* const t = templates[number(w[1]) % templates.size()];
        SKIP_IF(objectManager->m_allRegisteredObjects.size() > 40);
        if (dynamic_cast<ShotTemplate*>(t)) { note("= made", make(t, w[2] == "1", w, 3)); return; }
        IObject* const o = t->createObject();
        o->setAbsoluteTransformation(mat_at(w, 3));
        o->init();
        note("= made", o);
        return;
    }
    if (op == "create")
    {
        SKIP_IF(objectManager->m_allRegisteredObjects.size() > 40);
        const Mat4 place = mat_at(w, 3);
        note("= made", objectManager->createObject(templates[number(w[1]) % templates.size()], flag_word(w[2]), &place));
        return;
    }
    if (op == "hang")
    {
        IObject *above = pick(w[1]), *below = pick(w[2]);
        SKIP_IF(!above || !below || above->m_parent || below->m_parent || above->m_template == below->m_template || pooled(above) || pooled(below)
                || above->m_objectCacheId || below->m_objectCacheId || above->isObjectDestroyed() || below->isObjectDestroyed());
        above->addChild(below);
        return;
    }
    if (op == "kill") { IObject* o = pick(w[1]); SKIP_IF(!o || pooled(o) || holds_a_trail(o)); objectManager->destroyObject(o); return; }
    vector<Shot*> all;
    for (Shot* s : shots()) if (!pooled(s) && !s->isObjectDestroyed()) all.push_back(s);
    SKIP_IF(all.empty());
    Shot* const s = all[number(w[1]) % all.size()];
    if (op == "launch")
    {
        IObject *weapon = pick(w[2]), *vehicle = pick(w[3]);
        s->setLauncherWeapon(weapon);
        s->setLauncherVehicle(vehicle);
        s->setPlayer(w[4] == "1" ? as<IPlayer>(player_one()) : 0);
        s->setTeam(number(w[5]));
        s->activate();
        s->initOnLaunch();
        s->postInit();
        return;
    }
    if (op == "hit")
    {
        const bool yes = s->handleCollision(pick(w[2]), vec_at(w, 3), vec_at(w, 6), vec_at(w, 9), number(w[12]), number(w[13]), 0, 0);
        out.push_back(yes ? "= true" : "= false");
        return;
    }
    if (op == "tell") { s->handleMessage(TemplateMessage(number(w[2])), 0, false); return; }
    if (op == "go") { s->detonate(w[2] == "1"); return; }
    if (op == "bounce") { out.push_back(s->ricochet(vec_at(w, 2), vec_at(w, 5), vec_at(w, 8), from_bits(w[11])) ? "= true" : "= false"); return; }
    if (op == "through") { out.push_back(s->penetrate(pick(w[2]), vec_at(w, 3), number(w[6]), number(w[7]), from_bits(w[8])) ? "= true" : "= false"); return; }
    if (op == "damage") { out.push_back(text("= %u", bits(s->getDamage(vec_at(w, 2))))); return; }
    if (op == "ask") { const float left = s->getTimeToLive(); out.push_back(text("= %d %u", s->canTK(), bits(left))); return; }
    if (op == "water") { s->setUnderWater(from_bits(w[2])); return; }
    if (op == "aim") { if (s->parts[2]) { IObject* const o = pick(w[2]); s->parts[2]->answers.target = o ? o->getWeakPtr() : WeakPtr<IObject>(); } return; }
    if (op == "round")
    {
        Shot* const o = all[number(w[2]) % all.size()];
        SKIP_IF(o == s);
        o->turnIntoTracer(w[3] == "1");
        s->setAssociatedTracer(o);
        return;
    }
    if (op == "guess")
    {
        Shot* const o = all[number(w[2]) % all.size()];
        SKIP_IF(o == s || o->m_localPredictedWeak || o->m_interpolationProxyWeak);
        s->setLocalPredictedProjectile(w[3] == "1" ? o : 0);
        return;
    }
    PointPhysicsNode* const n = node_of(s);
    if (op == "predict")
    {
        GenericProjectileNetworkable* const net = static_cast<GenericProjectileNetworkable*>(s->getNetworkable());
        SKIP_IF(!net);
        net->m_forceFullUpdate = w[2] == "1";
        auto& record = net->m_records[net->m_head];
        record.rotation.x = from_bits(w[4]); record.rotation.y = from_bits(w[5]); record.rotation.z = from_bits(w[6]); record.rotation.w = from_bits(w[7]);
        record.position = vec_at(w, 8);
        net->predict(from_bits(w[3]));
        return;
    }
    SKIP_IF(!n);
    if (op == "speed")
    {
        n->setPositionalSpeed(vec_at(w, 2));
        n->setRotationalSpeed(vec_at(w, 5));
        n->setPositionalAcceleration(vec_at(w, 8));
        n->setIsAwake();
        return;
    }
    if (op == "off") { n->setHasSeparatePhysicsUpdate(w[2] == "1"); n->setEnabled(w[3] == "1"); return; }
    fprintf(stderr, "line %d: unknown step %s\n", line_number, op.c_str());
    exit(2);
}

template <class T> static T* weak_target(void* control) { return control ? static_cast<T*>(static_cast<typename WeakPtr<IObject>::Ctrl*>(control)->target) : 0; }
// 0 no geometry, 1 its own, 2 that of a tracer.
static int look_of(Shot* s)
{
    const Geometry* const g = static_cast<const Geometry*>(s->m_geometry);
    return !g ? 0 : g->of == static_cast<const void*>(static_cast<const ShotTemplate*>(s->m_template)) ? 1 : 2;
}
static unsigned tracer_of(Shot* s)
{
    WeakPtr<IProjectileObject>::Ctrl* const c = static_cast<WeakPtr<IProjectileObject>::Ctrl*>(s->m_associatedTracerWeak);
    return c && c->target ? number_of(static_cast<IObject*>(static_cast<Shot*>(c->target))) : 0;
}
// Without the flag for a size that was not measured: the size of a mesh is not a matter of projectiles.
static unsigned flags_of(const IObject* o) { return o->m_flags & ~0x40000000u; }
static void print_all()
{
    for (const auto& e : objectManager->m_allRegisteredObjects)
    {
        Shot* const s = dynamic_cast<Shot*>(e.second);
        if (!s) { out.push_back(text("o %u %u %d ", e.first, flags_of(e.second), e.second->isObjectDestroyed()) + show(e.second->getAbsoluteTransformation())); continue; }
        out.push_back(text("p %u %u %d %d ", e.first, flags_of(s), s->isObjectDestroyed(), int(s->getUpdateFrequencyType())) + show(s->getAbsoluteTransformation()));
        out.push_back(text("  %d%d%d%d%d%d%d type %d damage %u hit %d %d %u ", s->m_isActive, s->m_byte181, s->m_byte1FC, s->m_localPredict, s->m_byte206, s->m_byte20C,
                           s->m_countHit, s->m_explosionType, bits(s->m_damage), s->m_dword1C4, s->m_tick1C8, number_of(weak_target<IObject>(s->m_targetObjectWeak)))
                      + show(s->m_vector1CC) + " " + show(s->m_vec1D8)
                      + text(" launch %u %u %d %d ", bits(s->m_exactLaunchTime), bits(s->m_worldLaunchTime), s->m_dword1BC, s->m_dword1B8) + show(s->m_startPos)
                      + text(" shown %u look %d player %d", s->m_playedImpactEffectAtTick, look_of(s), s->getPlayer() != 0));
        out.push_back(text("  with %u %u %u %u %u %u team %d before ", tracer_of(s), number_of(weak_target<IObject>(s->m_localPredictedWeak)),
                           number_of(weak_target<IObject>(s->m_interpolationProxyWeak)), number_of(s->m_trailEffectObject),
                           number_of(s->getLauncherWeapon()), number_of(s->getLauncherVehicle()), s->m_team)
                      + show(s->m_vec210) + " " + show(s->m_vec22C));
        PointPhysicsNode* const n = node_of(s);
        if (!n) continue;
        out.push_back(text("  body %d%d %d lod %d water %u ", n->getEnabled(), n->getHasSeparatePhysicsUpdate(), n->getIsSleeping(), n->getOtherCollisionLod(), bits(n->getUnderWater()))
                      + show(n->getPositionalSpeed()) + " " + show(n->getPositionalAcceleration()) + " " + show(n->getLocalLinearSpeed()) + " " + show(n->getLinearIntegrationVelocity())
                      + " " + show(n->getAbsolutePositionalSpeed()) + " turns " + show(n->getRotationalSpeed()) + " " + show(n->getRotationalAcceleration()));
    }
}

// Two normal numbers are made at once, and the second waits outside of every Random.
static void drop_waiting_number()
{
    Random used, fresh;
    used.getNormal();
    if (used.getRaw() != fresh.getRaw()) used.getNormal();
}

static void start_again()
{
    if (objectManager)
    {
        objectManager->deleteAllRegisteredObjects();
        out.clear();
    }
    templates.clear();
    WorldPref::mTickCount = 0;
    WorldPref::mWorldTime = 0;
    exact_time = 0;
    Rand = Random();
    drop_waiting_number();
    eventManager = new EventManager;
    for (int category = 0; category < 12; ++category)
        for (unsigned id = 0; id < 40; ++id) eventManager->registerEvent(EventCategory(category), id, "event");
    objectManager = Object::mObjectManager = new ObjectManager;
    physicsNodeManager = new PhysicsNodeManager;
    materialManager = new MaterialManager;
}

static void stopped(int signal)
{
    fprintf(stderr, "the C++ stopped with signal %d at line %d\n", signal, line_number);
    _exit(3);
}

int main(int argc, char** argv)
{
    std::signal(SIGABRT, stopped);
    std::signal(SIGSEGV, stopped);

    static Table class_table, lists, decals, logic, names, templates_table, infos, info, geometries, collisions, system, renderer, view, forces, bodies, main_game;
    class_table.on(static_cast<IBase* (ClassManager::*)(unsigned, unsigned, IBase*)>(&ClassManager::createInstance),
                   +[](void*, unsigned id, unsigned, IBase*) -> void* {
                       if (id == CID_GenericProjectileNetworkable) return static_cast<io::INetworkable*>(new GenericProjectileNetworkable);
                       return stand_in(lists);
                   })
        .on(&ClassManager::getSingleton, +[](void*, const string&) { return stand_in(decals); });
    classManager = as<ClassManager>(stand_in(class_table));
    bodies.on(&ResponsePhysicsManager::addObject, +[](void*, IObject* o) { out.push_back(text("body add %u", o->getObjectId())); })
        .on(&ResponsePhysicsManager::removeObject, +[](void*, IObject* o) { out.push_back(text("body remove %u", o->getObjectId())); });
    responsePhysicsManager = as<ResponsePhysicsManager>(stand_in(bodies));
    // As Game::destroyObject.
    main_game.on(static_cast<bool (IGame::*)(IObject*)>(&IGame::destroyObject),
                 +[](void*, IObject* o) -> int { if (o) objectManager->destroyObject(o); return o != 0; });
    game = as<IGame>(stand_in(main_game));
    logic.on(&IGameLogic::getTeamDropVehicle, +[](void*, int) { static string none; return &none; });
    logic.on(&IGameLogic::addProjectile, +[](void*, IObject* o) { note("listed", o); })
        .on(&IGameLogic::removeProjectile, +[](void*, IObject* o) { note("unlisted", o); })
        .on(&IGameLogic::doImpact, +[](void*, int own, int material, MaterialCollisionType kind, const Vec3& place, const Vec3& normal, const Vec3& forward,
                                       IObject* o, IObject*, IProjectileObject*, CollisionFaceInfo*, Vec3, bool) {
            note(text("impact %d %d %d ", own, material, int(kind)) + show(place) + " " + show(normal) + " " + show(forward), o);
        });
    gameLogic = as<IGameLogic>(stand_in(logic));
    names.on(static_cast<void (INametagManager::*)(IObject*)>(&INametagManager::addTouchItem), +[](void*, IObject* o) { note("marked", o); })
        .on(static_cast<void (INametagManager::*)(int, void*)>(&INametagManager::removeItem), +[](void*, int, void* o) { note("unmarked", static_cast<Shot*>(o)); });
    SingletonServer::m_iNametagManager = as<INametagManager>(stand_in(names));
    templates_table.on(static_cast<IObjectTemplate* (ObjectTemplateManager::*)(const string&) const>(&ObjectTemplateManager::getTemplate), &find_template);
    objectTemplateManager = as<ObjectTemplateManager>(stand_in(templates_table));
    infos.on(static_cast<io::INetworkableInfo* (io::INetworkableInfoManager::*)(const string&) const>(&io::INetworkableInfoManager::getInfo),
             +[](void*, const string&) { return stand_in(info); });
    io::networkableInfoManager = as<IBase>(stand_in(infos));
    info.on(&io::INetworkableInfo::getPredictionMode, +[](void*) { return int(io::PMNone); });
    // The geometry of a tracer is known by the name of its template, and nothing has the name "nothing".
    geometries.on(static_cast<geom::IGeometryTemplate* (geom::IGeometryTemplateManager::*)(const ::renddx9abi::HostString&)>(&geom::IGeometryTemplateManager::getTemplate),
                  +[](void*, const string& name) { return name == "nothing" ? 0 : stand_in(tracer_geometry_table()); });
    g_geometryTemplateManager = as<IBase>(stand_in(geometries));
    system.on(&System::getExactTime, +[](void*) { return exact_time; });
    g_system = as<System>(stand_in(system));
    static Mat4 camera = Mat4::getIdentity();
    view.on(&dx9rend::IRenderView::getFarPlane, +[](void*) { return 1000.0f; })
        .on(&dx9rend::IRenderView::getFov, +[](void*) { return 1.0f; })
        .on(&dx9rend::IRenderView::getViewMatrixPtr, +[](void*) { return &camera; });
    renderer.on(&dx9rend::IRenderer::getRenderView, +[](void*) { return stand_in(view); });
    g_renderer = as<IBase>(stand_in(renderer));
    collisionManager = as<CollisionManager>(stand_in(collisions));
    settings = new SettingsRepostitory;
    settings->boolSet("GSUseObjectCache", !strcmp(argv[1], "pool"));
    // The wind is that of the game's own class, which nothing ever sets.
    forces.on(&IPhysicsSystem::getGravity, +[](void*) { return -9.81f; })
        .on(&IPhysicsSystem::getWind, +[](void*) { return Vec3{0, 0, 0}; });
    basicPhysicsSystem = as<IBase>(stand_in(forces));

    std::ifstream script(argv[2]);
    string line;
    while (std::getline(script, line))
    {
        ++line_number;
        const Words w = split(line, ' ');
        if (w[0] == "new") start_again();
        if (w[0] == "template" || w[0] == "prop" || w[0] == "air" || w[0] == "wet" || w[0] == "draw" || w[0] == "slot" || w[0] == "tpart"
            || w[0] == "entry" || w[0] == "material")
        {
            declare(w);
            continue;
        }
        out.push_back("> " + line);
        run(w);
        if (w[0] != "shoot") print_all();
        for (const string& s : out) { fputs(s.c_str(), stdout); fputc('\n', stdout); }
        out.clear();
    }
    return argc != 3;
}
