// Drives the real C++ Networkable receive and predict code with fake world objects and prints every field.
// The same script runs in checks/programs/check_n2 and must print the same lines.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "Core/BuildConfig.h"
#include "Core/PlatformCompat.h"
#include "Core/Ids.h"
#include "Core/System.h"
#include "Core/Debug.h"
#include "Game/Utility/Vars.h"
#include "IO/BitStream.h"
#include "IO/Network/NetworkableBase.h"
#include "IO/Network/INetworkable.h"
#include "IO/Network/NetworkManager.h"
#include "IO/Network/NetworkStats.h"
#include "Game/Objects/Networkables/Networkables.h"
#include "Game/Objects/Networkables/ControlPointNetworkable.h"
#include "Game/Objects/IObject.h"
#include "Game/Objects/Object.h"
#include "Game/Objects/Base/Bundle.h"
#include "Game/Objects/Game/ControlPoint.h"
#include "Game/Objects/Game/TargetObject.h"
#include "Game/Objects/Item.h"
#include "Game/Objects/Game/Triggerable.h"
#include "Game/Objects/Game/RotationalBundle.h"
#include "Game/Objects/RotationalBundleTemplate.h"
#include "Game/Objects/Game/EngineBase.h"
#include "Game/Objects/Game/Spring.h"
#include "Game/Objects/EngineTemplate.h"
#include "Game/Objects/Projectiles/GenericProjectile.h"
#include "Game/Objects/Game/PlayerControlObject.h"
#include "Scene/Object/ObjectTypes/Game/IPlayerControlObject.h"
#include "Physics/PhysicsSpring.h"
#include "Game/Objects/GameLogicComp/IArmorGLComp.h"
#include "Game/Objects/GameLogicComp/ArmorGLComp.h"
#include "Physics/IResponsePhysics.h"
#include "Physics/IPhysicsNode.h"
using namespace dice::hfe;
using namespace dice::hfe::world;
using namespace dice::hfe::io;
typedef object_detail::LayoutAccess L;

static unsigned bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }
static float unf(unsigned u) { float f; std::memcpy(&f, &u, 4); return f; }
static Vec3 vec3(float x, float y, float z) { Vec3 v; v.x=x; v.y=y; v.z=z; return v; }

// ---------------- stand-ins for the rest of the game ----------------
namespace dice { namespace hfe {
namespace WorldPref {
unsigned int mTickCount = 0;
double mTickTime = 1.0 / 30.0;
int getTickCount() { return (int)mTickCount; }
double getWorldTime() { return 0.0; }
}
namespace io {
int StatePrecisionFull = 3;
NetworkManager* networkManager = 0;
static unsigned char nm_buf[512] = {0};
float g_interp = 100.0f;
float g_extrap = 100.0f;
INetworkable::INetworkable() {}
INetworkable::~INetworkable() {}
void INetworkable::reset() {}
void INetworkable::addedToManager() {}
void INetworkable::removedFromManager() {}
void INetworkable::setGhostActive(bool) {}
unsigned int INetworkable::getMinimumBitSize() const { return 0; }
UpdateInterval INetworkable::getAverageUpdateDeltaTime() const { return 0.0f; }
void INetworkable::setNetworkableInfo(INetworkableInfo* i) { m_networkableInfo = i; }
RegistredNetworkStats::RegistredNetworkStats(const std::string& n, const Vec3& c) : m_name(n), m_writeBits(0), m_readBits(0), m_colour(c) {}
}
namespace world { IObject* objectManager = 0; }
}}

std::map<unsigned short, IObject*> g_targets;
namespace dice { namespace hfe {
int* Vars::getInt(const char* name, int d) { static std::map<std::string,int*> m; auto it = m.find(name); if (it == m.end()) { int* p = new int(d); m[name] = p; return p; } return it->second; }
float* Vars::getFloat(const char* name, float d) { static std::map<std::string,float*> m; auto it = m.find(name); if (it == m.end()) { float* p = new float(d); m[name] = p; return p; } return it->second; }
Debug::Debug(DebugType, const std::string&, int, const std::string&) {}
Debug::~Debug() {}
std::string formatString(const char*, ...) { return std::string(); }
namespace io {
IObject* NetworkManager::getObject(unsigned short id) { auto it = g_targets.find(id); return it == g_targets.end() ? 0 : it->second; }
}
namespace world {
IObject* getRootParent(const IObject* p) { while (p && p->getParent()) p = p->getParent(); return const_cast<IObject*>(p); }
io::INetworkable* IObject::getNetworkable() const { return m_networkable; }
}}}

void* operator new(std::size_t n) { void* p = std::malloc(n ? n : 1); if (p) std::memset(p, 0, n); return p; }
void* operator new[](std::size_t n) { void* p = std::malloc(n ? n : 1); if (p) std::memset(p, 0, n); return p; }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
static void missing_vcall(void*) { std::fprintf(stderr, "unexpected virtual call\n"); std::abort(); }
struct Fake {
    alignas(16) unsigned char d[8192];
    std::vector<void*> vt;
    Fake() : d(), vt(320, (void*)&missing_vcall) { std::memset(d, 0, sizeof(d)); *(void**)d = vt.data(); }
    template <class T> T* as() { return reinterpret_cast<T*>(d); }
    void slot(int off, void* fn) { vt[off / 8] = fn; }
};

static void *g_rot_setstate = 0;
static int g_rot_state_calls = 0;
static int g_engine_type = 0;
static int g_gear_change = 0;
static float g_max_angle = 0.0f;
static unsigned char g_grip = 0;
static IObject* g_spring_engine = 0;
static GenericProjectile* g_local_proj = 0;
static int g_proj_detonate_calls = 0;
static int g_proj_stop_calls = 0;
static int g_proj_flags_cleared = 0;
static int g_proj_detonate_flag = 0;
static int g_mode = 1;
static io::INetworkable* g_item_net = 0;
struct Holder;
static Holder* g_item_holder = 0;
static Holder* g_seat_holder = 0;
static ObjectManager* g_objectManager = 0;

static void *qi_self(void* s) { return s; }
static void *qi_iobject(void* s) { return s; }
static int cp_getTeam(void* s) { return static_cast<ControlPoint*>(s)->m_team; }
static int cp_getFlag(void* s) { return static_cast<ControlPoint*>(s)->m_currentFlagTeam; }
static int cp_getCapture(void* s) { return static_cast<ControlPoint*>(s)->m_capturingState; }
static void cp_setTeam(void* s, unsigned v) { static_cast<ControlPoint*>(s)->m_team = (int)v; }
static void cp_setRate(void* s, float v) { static_cast<ControlPoint*>(s)->m_takeOverChangePerSecond = v; }
static void cp_setAllow(void* s, int team, bool v) { static_cast<ControlPoint*>(s)->m_allowCaptureByTeam[team] = v; }
static void cp_setFlag(void* s, int team, bool) { static_cast<ControlPoint*>(s)->m_currentFlagTeam = team; }
static void cp_setCapture(void* s, int v) { static_cast<ControlPoint*>(s)->m_capturingState = v; }
static int cp_updateFlag(void* s) { (void)s; return 0; }

static void target_setAbsolutePosition(void* s, const Vec3& v) {
    static_cast<TargetObject*>(s)->m_absoluteTransformation.m[12] = v.x;
    static_cast<TargetObject*>(s)->m_absoluteTransformation.m[13] = v.y;
    static_cast<TargetObject*>(s)->m_absoluteTransformation.m[14] = v.z;
}
void TargetObject::setTargetActive(bool a, bool n) { m_targetActive = a; m_notifyOnDeactivate = n; }

static const Mat4& obj_getAbsolute(void* s) { return static_cast<Object*>(s)->m_absoluteTransformation; }
static const Mat4& obj_getRelative(void* s) { return static_cast<Object*>(s)->m_absoluteTransformation; }
static void obj_setAbsolute(void* s, const Mat4& m) { static_cast<Object*>(s)->m_absoluteTransformation = m; }
static void obj_setRelative(void* s, const Mat4& m) { static_cast<Object*>(s)->m_absoluteTransformation = m; }
static void obj_setRelativePosition(void* s, const Vec3& v) {
    static_cast<Object*>(s)->m_absoluteTransformation.m[12] = v.x;
    static_cast<Object*>(s)->m_absoluteTransformation.m[13] = v.y;
    static_cast<Object*>(s)->m_absoluteTransformation.m[14] = v.z;
}

static void item_setOwner(void* s, int v) { static_cast<Item*>(s)->m_ownerId = v; }
static int item_getOwner(void* s) { return static_cast<Item*>(s)->m_ownerId; }
static int item_getType(void* s) { return static_cast<Item*>(s)->m_itemType; }
static bool item_enable(void* s) { static_cast<Item*>(s)->m_isEnabled = true; return true; }
static void item_disable(void* s) { static_cast<Item*>(s)->m_isEnabled = false; }
static bool item_isEnabled(void* s) { return static_cast<Item*>(s)->m_isEnabled; }
static void item_setTeam(void* s, int v) { static_cast<Item*>(s)->m_team = v; }
static int item_getTeam(void* s) { return static_cast<Item*>(s)->m_team; }
static void* item_getNet(void* s) { (void)s; return g_item_net; }

struct FakeArmor { Fake base; float hp; float maxHit; float maxWreck; Vec3 lastDir; };
static void armor_setHp(void* s, float v) { reinterpret_cast<FakeArmor*>(s)->hp = v; }
static float armor_getHp(void* s) { return reinterpret_cast<FakeArmor*>(s)->hp; }
static float armor_maxHit(void* s) { return reinterpret_cast<FakeArmor*>(s)->maxHit; }
static float armor_maxWreck(void* s) { return reinterpret_cast<FakeArmor*>(s)->maxWreck; }
static void armor_setLast(void* s, const Vec3& v, bool) { reinterpret_cast<FakeArmor*>(s)->lastDir = v; }
static const Vec3& armor_getLast(void* s) { return reinterpret_cast<FakeArmor*>(s)->lastDir; }

void TriggerableTarget::setPos(Vec3 v) { m_current = v; }
void TriggerableTarget::setRot(Vec3 v) { m_vector15C = v; }

void RotationalBundle::setState() { g_rot_state_calls += 1; }

static void engine_setGearChange(void* s, int v) { (void)s; g_gear_change = v; }
static int engine_getGearChange(void* s) { (void)s; return g_gear_change; }
static int engine_getType(void* s) { (void)s; return g_engine_type; }
static void engine_setRot(void* s, const Vec3& v) { static_cast<EngineBase*>(s)->m_currentRotation = v; }
static void engine_setRate(void* s, const Vec3& v) { static_cast<EngineBase*>(s)->m_currentRotationalSpeed = v; }
static float engine_template_maxAngle(void* s) { (void)s; return g_max_angle; }

static IObject* spring_getEngine2(void*) { return g_spring_engine; }
static unsigned char grip_permanent2(void*) { return g_grip; }

struct FakePhysics { Fake base; bool mobile; Vec3 speed; int ops; int sets; unsigned char grip; };
static bool phys_getMobile(void* s) { return reinterpret_cast<FakePhysics*>(s)->mobile; }
static void phys_setSpeed(void* s, const Vec3& v) { FakePhysics* p = reinterpret_cast<FakePhysics*>(s); p->speed = v; p->sets += 1; }
static void phys_zero(void* s) { reinterpret_cast<FakePhysics*>(s)->ops += 1; }
static bool phys_getEnabled(void* s) { (void)s; return true; }
static bool phys_getSeparate(void* s) { (void)s; return false; }

static int info_getMode(void* s) { (void)s; return g_mode; }

static void proj_updateFlags(void* s, unsigned set, unsigned clear) {
    IObject* o = static_cast<IObject*>(s);
    o->m_flags = (o->m_flags & ~clear) | set;
    if (clear) g_proj_flags_cleared += 1;
}
static void proj_setAbsPos(void* s, const Vec3& v) { obj_setRelativePosition(s, v); }
static const Vec3& proj_getAbsPos(void* s) {
    static Vec3 tmp;
    Object* o = static_cast<Object*>(s);
    tmp.x = o->m_absoluteTransformation.m[12]; tmp.y = o->m_absoluteTransformation.m[13]; tmp.z = o->m_absoluteTransformation.m[14];
    return tmp;
}
void GenericProjectile::stopEffects() { g_proj_stop_calls += 1; }
void GenericProjectile::setDetonate(bool v) { g_proj_detonate_flag = v ? 1 : 0; }
bool GenericProjectile::getDetonate() const { return g_proj_detonate_flag != 0; }
static void proj_detonate(void* s, bool v) { (void)s; if (v) { g_proj_detonate_calls += 1; g_proj_detonate_flag = 1; } }
static void* proj_getLocal(void* s) { (void)s; return g_local_proj; }
static const Mat4& proj_getAbs(void* s) { return static_cast<Object*>(s)->m_absoluteTransformation; }
static const Mat4& proj_getRel(void* s) { return static_cast<Object*>(s)->m_absoluteTransformation; }
static void proj_setAbs(void* s, const Mat4& m) { static_cast<Object*>(s)->m_absoluteTransformation = m; }
static void proj_setRel(void* s, const Mat4& m) { static_cast<Object*>(s)->m_absoluteTransformation = m; }

struct FakePlayer {
    Fake base;
    std::map<int, ICameraObject*> cams;
    std::vector<IObject*> weapons[3];
    int active[3];
    IObject* occupant;
    bool childActive;
    bool occupies;
    bool ducking;
};
static void* pco_queryInterface(void* s, unsigned iid) { (void)iid; return s; }
static void* pco_getWeapons(void* s, int slot) { return &reinterpret_cast<FakePlayer*>(s)->weapons[slot]; }
static void* pco_getActive(void* s, int slot) {
    FakePlayer* p = reinterpret_cast<FakePlayer*>(s);
    int i = p->active[slot];
    if (i < 0 || i >= (int)p->weapons[slot].size()) return 0;
    return p->weapons[slot][i];
}
static void pco_setActive(void* s, IObject* w, int slot) {
    FakePlayer* p = reinterpret_cast<FakePlayer*>(s);
    int idx = -1;
    for (size_t i = 0; i < p->weapons[slot].size(); ++i) if (p->weapons[slot][i] == w) { idx = (int)i; break; }
    p->active[slot] = idx;
}
static void* pco_getCameras(void* s) { return &reinterpret_cast<FakePlayer*>(s)->cams; }
static bool pco_getDucking(void* s) { return reinterpret_cast<FakePlayer*>(s)->ducking; }
static void pco_setDucking(void* s, bool v) { reinterpret_cast<FakePlayer*>(s)->ducking = v; }
static bool pco_childActive(void* s) { return reinterpret_cast<FakePlayer*>(s)->childActive; }
static IObject* pco_occupant(void* s) { return reinterpret_cast<FakePlayer*>(s)->occupant; }
static bool pco_occupies(void* s) { return reinterpret_cast<FakePlayer*>(s)->occupies; }

struct Holder {
    Fake obj, templateObj, infoObj, springEngine;
    FakeArmor armor;
    FakePhysics phys;
    FakePhysics springPhys;
    FakePlayer player;
    NetworkableBase* net;
};
static std::vector<Holder*> g_all;
static Holder* make_holder() { Holder* h = new Holder(); g_all.push_back(h); return h; }
static void reset_all() {
    for (Holder* h : g_all) { delete h->net; delete h; }
    g_all.clear(); g_targets.clear(); g_item_net = 0; g_item_holder = 0; g_seat_holder = 0;
    g_rot_state_calls = 0; g_gear_change = 0; g_proj_detonate_calls = 0; g_proj_stop_calls = 0; g_proj_flags_cleared = 0; g_proj_detonate_flag = 0;
}

static void set_slot(Fake& f, int off, void* fn) { f.slot(off, fn); }

static Holder* make_kind(const std::string& kind) {
    Holder* h = make_holder();
    Fake& o = h->obj;
    o.slot(0x18, (void*)&qi_self);
    if (kind == "cp") {
        o.slot(0x310, (void*)&cp_getTeam); o.slot(0x378, (void*)&cp_getFlag);
        o.slot(0x340, (void*)&cp_getCapture); o.slot(0x308, (void*)&cp_setTeam);
        o.slot(0x318, (void*)&cp_setRate); o.slot(0x3b0, (void*)&cp_setAllow);
        o.slot(0x370, (void*)&cp_setFlag); o.slot(0x338, (void*)&cp_setCapture);
        o.slot(0x380, (void*)&cp_updateFlag);
        h->net = new ControlPointNetworkable();
    } else if (kind == "target") {
        o.slot(0xe0, (void*)&target_setAbsolutePosition);
        h->net = new TargetObjectNetworkable();
    } else if (kind == "item") {
        o.slot(0x1d0, (void*)&obj_getRelative); o.slot(0x108, (void*)&obj_getAbsolute);
        o.slot(0x1d8, (void*)&obj_setRelative); o.slot(0x118, (void*)&obj_setAbsolute);
        o.slot(0x310, (void*)&item_setOwner); o.slot(0x318, (void*)&item_getOwner);
        o.slot(0x328, (void*)&item_getType); o.slot(0x330, (void*)&item_enable);
        o.slot(0x338, (void*)&item_disable); o.slot(0x340, (void*)&item_isEnabled);
        o.slot(0x348, (void*)&item_setTeam); o.slot(0x350, (void*)&item_getTeam);
        o.slot(0x1b0, (void*)&item_getNet);
        h->net = new ItemNetworkable();
    } else if (kind == "destroyable") {
        h->armor.base.slot(0x70, (void*)&armor_setHp); h->armor.base.slot(0x78, (void*)&armor_getHp);
        h->armor.base.slot(0x108, (void*)&armor_maxHit); h->armor.base.slot(0x110, (void*)&armor_maxWreck);
        h->armor.base.slot(0x178, (void*)&armor_setLast); h->armor.base.slot(0x180, (void*)&armor_getLast);
        h->net = new DestroyableObjectNetworkable();
    } else if (kind == "trigger") {
        o.slot(0x1d0, (void*)&obj_getRelative); o.slot(0x108, (void*)&obj_getAbsolute);
        h->net = new TriggerableTargetNetworkable();
    } else if (kind == "rot") {
        h->net = new RotationalBundleNetworkable();
    } else if (kind == "engine") {
        o.slot(0x358, (void*)&engine_getType); o.slot(0x360, (void*)&engine_getGearChange);
        o.slot(0x368, (void*)&engine_setGearChange); o.slot(0x300, (void*)&engine_setRot);
        o.slot(0x310, (void*)&engine_setRate);
        h->templateObj.slot(0x2a8, (void*)&engine_template_maxAngle);
        h->net = new EngineNetworkable();
    } else if (kind == "spring") {
        o.slot(0x300, (void*)&spring_getEngine2); o.slot(0x1c8, (void*)&obj_setRelativePosition);
        o.slot(0x1d0, (void*)&obj_getRelative); o.slot(0x108, (void*)&obj_getAbsolute);
        h->springEngine.slot(0x358, (void*)&engine_getType);
        h->springPhys.base.slot(0x100, (void*)&grip_permanent2);
        h->net = new SpringNetworkable();
    } else if (kind == "seat") {
        Fake& pb = h->player.base;
        pb.slot(0x18, (void*)&qi_self);
        pb.slot(0x78, (void*)&pco_getCameras); pb.slot(0xe0, (void*)&pco_getActive);
        pb.slot(0xe8, (void*)&pco_getWeapons); pb.slot(0xf0, (void*)&pco_setActive);
        pb.slot(0x260, (void*)&pco_getDucking); pb.slot(0x258, (void*)&pco_setDucking);
        pb.slot(0x280, (void*)&pco_childActive); pb.slot(0x28, (void*)&pco_occupant);
        pb.slot(0x20, (void*)&pco_occupies);
        h->net = new PlayerControlObjectNetworkable();
    } else if (kind == "proj") {
        o.slot(0x1d0, (void*)&proj_getRel); o.slot(0x108, (void*)&proj_getAbs);
        o.slot(0x1d8, (void*)&proj_setRel); o.slot(0x118, (void*)&proj_setAbs);
        o.slot(0xe0, (void*)&proj_setAbsPos); o.slot(0xd8, (void*)&proj_getAbsPos);
        o.slot(0x1c8, (void*)&obj_setRelativePosition);
        o.slot(0x518, (void*)&proj_getLocal);
        o.slot(0xc0, (void*)&proj_updateFlags);
        o.slot(0x308, (void*)&proj_detonate);
        o.slot(0x1b0, (void*)&item_getNet);
        o.slot(0x60, (void*)&proj_getAbs); // template pointer is at Object +0x60, read inline
        h->armor.base.slot(0x70, (void*)&armor_setHp); h->armor.base.slot(0x78, (void*)&armor_getHp);
        h->armor.base.slot(0x108, (void*)&armor_maxHit); h->armor.base.slot(0x110, (void*)&armor_maxWreck);
        h->phys.base.slot(0x268, (void*)&phys_getMobile); h->phys.base.slot(0xd0, (void*)&phys_setSpeed);
        h->phys.base.slot(0xd8, (void*)&phys_zero); h->phys.base.slot(0xf0, (void*)&phys_zero);
        h->phys.base.slot(0xf8, (void*)&phys_zero); h->phys.base.slot(0x100, (void*)&phys_zero); h->phys.base.slot(0x108, (void*)&phys_zero);
        h->phys.base.slot(0x1c, (void*)&phys_getEnabled); h->phys.base.slot(0x208, (void*)&phys_getSeparate);
        h->net = new GenericProjectileNetworkable();
    } else if (kind == "kit") {
        h->net = new KitNetworkable();
    }
    return h;
}

static float tokf(const std::string& s) { return unf((unsigned)strtoul(s.c_str(), 0, 10)); }
static int toki(const std::string& s) { return (int)strtol(s.c_str(), 0, 10); }

static void show_vec(const char* name, const Vec3& v) { std::printf(" %s %u %u %u", name, bits(v.x), bits(v.y), bits(v.z)); }
static void show_ring(int count, int head, int tail, int prev, int next, bool force) {
    std::printf(" ring %d %d %d %d %d %d", count, head, tail, prev, next, force ? 1 : 0);
}
static void print_holder(Holder* h, const std::string& k) {
    std::printf("%s", k.c_str());
    if (k == "cp") {
        auto* cp = h->obj.as<ControlPoint>(); auto* n = static_cast<ControlPointNetworkable*>(h->net);
        std::printf(" %d %d %u %u %d %d %d %d", cp->m_team, (int)cp->m_isNeutral, bits(cp->m_takeOverCounter),
            bits(cp->m_takeOverChangePerSecond), (int)cp->m_allowCaptureByTeam[0], (int)cp->m_allowCaptureByTeam[1],
            cp->m_currentFlagTeam, cp->m_capturingState);
        show_ring(n->m_count, n->m_head, n->m_tail, n->m_prev, n->m_next, n->m_forceFullUpdate);
        for (int i = 0; i < 4; ++i) { auto& r = n->m_baselines[i];
            std::printf(" rec %u %d %d %d %u %u %d %d %d %d", bits(r.time), (int)r.byte04, r.team, (int)r.bool158,
                bits(r.takeOverCounter), bits(r.takeOverChangePerSecond), (int)r.allowCaptureByTeam1,
                (int)r.allowCaptureByTeam2, r.flagTeam, r.capturingState); }
    } else if (k == "target") {
        auto* t = h->obj.as<TargetObject>(); auto* n = static_cast<TargetObjectNetworkable*>(h->net);
        std::printf(" %d %d %u %u %u", (int)t->m_targetActive, t->m_targetPlayerId,
            bits(t->m_absoluteTransformation.m[12]), bits(t->m_absoluteTransformation.m[13]), bits(t->m_absoluteTransformation.m[14]));
        show_ring(n->m_count, n->m_head, n->m_tail, n->m_prev, n->m_next, n->m_forceFullUpdate);
        for (int i = 0; i < 4; ++i) { auto& r = n->m_baselines[i];
            std::printf(" rec %u %d %u %u %u %d %d", bits(r.time), (int)r.byte04,
                bits(r.position.x), bits(r.position.y), bits(r.position.z), r.targetActive, r.targetPlayerId); }
    } else if (k == "item") {
        auto* it = h->obj.as<Item>(); auto* n = static_cast<ItemNetworkable*>(h->net);
        std::printf(" %d %d %d %d %u %u %u %u %u %u %u %u %u", it->m_ownerId, it->m_itemType, (int)it->m_isEnabled, it->m_team,
            bits(it->m_absoluteTransformation.m[12]), bits(it->m_absoluteTransformation.m[13]), bits(it->m_absoluteTransformation.m[14]),
            bits(it->m_absoluteTransformation.m[0]), bits(it->m_absoluteTransformation.m[1]), bits(it->m_absoluteTransformation.m[2]),
            bits(it->m_absoluteTransformation.m[4]), bits(it->m_absoluteTransformation.m[5]), bits(it->m_absoluteTransformation.m[6]));
        show_ring(n->m_count, n->m_head, n->m_tail, n->m_prev, n->m_next, n->m_forceFullUpdate);
        for (int i = 0; i < 4; ++i) { auto& r = n->m_records[i];
            std::printf(" rec %u %d %u %u %u %u %u %u %u %d %d %d %d", bits(r.time), (int)r.byte04,
                bits(r.position.x), bits(r.position.y), bits(r.position.z),
                bits(r.rotation.x), bits(r.rotation.y), bits(r.rotation.z), bits(r.rotation.w),
                r.ownerId, r.itemType, (int)r.enabled, r.team); }
    } else if (k == "destroyable") {
        auto* n = static_cast<DestroyableObjectNetworkable*>(h->net); auto& a = h->armor;
        std::printf(" %u %u %u %u", bits(a.hp), bits(a.lastDir.x), bits(a.lastDir.y), bits(a.lastDir.z));
        show_ring(n->m_count, n->m_head, n->m_tail, n->m_prev, n->m_next, n->m_forceFullUpdate);
        for (int i = 0; i < 4; ++i) { auto& r = n->m_baselines[i];
            std::printf(" rec %u %d %d %u %u %u", bits(r.time), (int)r.byte04, r.hitPoints,
                bits(r.lastHitDirection.x), bits(r.lastHitDirection.y), bits(r.lastHitDirection.z)); }
    } else if (k == "trigger") {
        auto* t = h->obj.as<TriggerableTarget>(); auto* n = static_cast<TriggerableTargetNetworkable*>(h->net);
        std::printf(" %d %d %u %u %u %u %u %u", t->m_state, t->m_cyclesRemaining,
            bits(t->m_current.x), bits(t->m_current.y), bits(t->m_current.z),
            bits(t->m_vector15C.x), bits(t->m_vector15C.y), bits(t->m_vector15C.z));
        show_ring(n->m_count, n->m_head, n->m_tail, n->m_prev, n->m_next, n->m_forceFullUpdate);
        for (int i = 0; i < 4; ++i) { auto& r = n->m_records[i];
            std::printf(" rec %u %d %u %u %u %u %u %u %d %d", bits(r.time), (int)r.used,
                bits(r.position[0]), bits(r.position[1]), bits(r.position[2]),
                bits(r.rotation[0]), bits(r.rotation[1]), bits(r.rotation[2]), r.field14C, r.field154); }
    } else if (k == "rot") {
        auto* b = h->obj.as<RotationalBundle>(); auto* n = static_cast<RotationalBundleNetworkable*>(h->net);
        show_vec("cur", b->m_currentRotation); show_vec("rate", b->m_currentRotationalSpeed);
        show_vec("ex", b->m_excessInput);
        std::printf(" statecalls %d", g_rot_state_calls);
        show_ring(n->m_count, n->m_head, n->m_tail, n->m_prev, n->m_next, n->m_forceFullUpdate);
        for (int i = 0; i < 4; ++i) { auto& r = n->m_records[i];
            std::printf(" rec %u %d %u %u %u %u %u %u %u %u %u %u", bits(r.time), (int)r.byte04,
                bits(r.speed[0]), bits(r.speed[1]), bits(r.speed[2]),
                bits(r.rotation[0]), bits(r.rotation[1]), bits(r.rotation[2]),
                bits(r.excessInput), bits(r.tail24[0]), bits(r.tail24[1]), bits(r.tail24[2])); }
    } else if (k == "engine") {
        auto* e = h->obj.as<EngineBase>(); auto* n = static_cast<EngineNetworkable*>(h->net);
        std::printf(" %d %d %d", e->m_gear, (int)e->m_wrecked, (int)e->m_byte208);
        show_vec("cur", e->m_currentRotation); show_vec("rate", e->m_currentRotationalSpeed);
        std::printf(" f %u %u %u %u %u %u %d %u %d %d %d %u", bits(e->m_input), bits(e->m_float1C8), bits(e->m_float1D4),
            bits(e->m_currentAngle), bits(e->m_soundInput), bits(e->m_dword1EC), (int)e->m_dword1F0,
            (unsigned)e->m_dword204, (int)e->m_engineRunning, g_gear_change, g_engine_type, bits(g_max_angle));
        show_ring(n->m_count, n->m_head, n->m_tail, n->m_prev, n->m_next, n->m_forceFullUpdate);
        for (int i = 0; i < 4; ++i) { auto& r = n->m_records[i];
            std::printf(" rec %u %d %d %d %u %u %u %u %u %u %u %u %u %d %d %d", bits(r.time), (int)r.byte04,
                (int)r.byte06, r.currentGear, bits(r.throttle), bits(r.angularRate),
                bits(r.forwardSpeed), bits(r.lateralSpeed), bits(r.field1C4), bits(r.field1D4), bits(r.field1D8),
                bits(r.excessRpm), bits(r.field1E4), (int)r.differentialNegative, (int)r.aboveThreshold,
                (int)r.isNegative); }
    } else if (k == "spring") {
        auto* sp = h->obj.as<PhysicsSpring>(); auto* n = static_cast<SpringNetworkable*>(h->net);
        auto* o = h->obj.as<Object>();
        std::printf(" %d %u %u %u %u %u %u %u", (int)n->m_flag54, bits(sp->m_deflection.x), bits(sp->m_deflection.y),
            bits(sp->m_deflection.z), bits(sp->m_wheelSpin), bits(o->m_absoluteTransformation.m[12]),
            bits(o->m_absoluteTransformation.m[13]), bits(o->m_absoluteTransformation.m[14]));
        show_ring(n->m_count, n->m_head, n->m_tail, n->m_prev, n->m_next, n->m_forceFullUpdate);
        for (int i = 0; i < 4; ++i) { auto& r = n->m_baselines[i];
            std::printf(" rec %u %d %u %u %u %u %u %u %u", bits(r.time), (int)r.byte04,
                bits(r.position.x), bits(r.position.y), bits(r.position.z),
                bits(r.springVector.x), bits(r.springVector.y), bits(r.springVector.z), bits(r.trailing)); }
    } else if (k == "seat") {
        auto* p = &h->player; auto* n = static_cast<PlayerControlObjectNetworkable*>(h->net);
        std::printf(" %d %d %d %d", p->ducking ? 1 : 0, p->active[0], p->active[1], p->active[2]);
        show_ring(n->m_count, n->m_head, n->m_tail, n->m_prev, n->m_next, n->m_forceFullUpdate);
        for (int i = 0; i < 4; ++i) { auto& r = n->m_records[i];
            std::printf(" rec %u %d %d %d %d %d", bits(r.time), (int)r.byte04,
                (int)r.weaponIndex[0], (int)r.weaponIndex[1], (int)r.weaponIndex[2], (int)r.isDucking); }
    } else if (k == "proj") {
        auto* pr = h->obj.as<GenericProjectile>(); auto* n = static_cast<GenericProjectileNetworkable*>(h->net);
        auto* o = h->obj.as<Object>();
        std::printf(" %u %d %d %u %u %u %u %u %u %u %u %u %u %u %u %u %d %u %d %d %d", (unsigned)o->m_flags, pr->m_dword1C4,
            g_proj_detonate_flag, bits(pr->m_vector1CC.x), bits(pr->m_vector1CC.y), bits(pr->m_vector1CC.z),
            bits(o->m_absoluteTransformation.m[12]), bits(o->m_absoluteTransformation.m[13]), bits(o->m_absoluteTransformation.m[14]),
            bits(o->m_absoluteTransformation.m[0]), bits(o->m_absoluteTransformation.m[1]), bits(o->m_absoluteTransformation.m[2]),
            bits(o->m_absoluteTransformation.m[4]), bits(o->m_absoluteTransformation.m[5]), bits(o->m_absoluteTransformation.m[6]),
            pr->m_tick1C8, (int)(pr->m_targetObjectWeak != 0), bits(n->m_predictTime),
            g_proj_detonate_calls, g_proj_stop_calls, g_proj_flags_cleared);
        std::printf(" p %u %u %u %u %d %d", bits(h->armor.hp), bits(h->phys.speed.x), bits(h->phys.speed.y), bits(h->phys.speed.z), h->phys.ops, h->phys.sets);
        show_ring(n->m_count, n->m_head, n->m_tail, n->m_prev, n->m_next, n->m_forceFullUpdate);
        for (int i = 0; i < 4; ++i) { auto& r = n->m_records[i];
            std::printf(" rec %u %d %u %u %u %u %u %u %u %d %d %u %u %u %d %d %d", bits(r.time), (int)r.byte04,
                bits(r.position.x), bits(r.position.y), bits(r.position.z),
                bits(r.rotation.x), bits(r.rotation.y), bits(r.rotation.z), bits(r.rotation.w),
                (int)r.detonate, r.field1C4,
                bits(r.vector1CC.x), bits(r.vector1CC.y), bits(r.vector1CC.z),
                r.hitPointsCeil, (int)r.hasTargetNetworkable, r.targetNetworkableId); }
    } else if (k == "kit") {
        auto* n = static_cast<KitNetworkable*>(h->net);
        std::printf(" %d %d", n->m_refCount, n->m_baselines == 0 ? 1 : 0);
    }
    std::printf("\n");
}

static std::string next_tok(std::istringstream& in) { std::string t; in >> t; return t; }
static void setup_holder(Holder* h, const std::string& k, std::istringstream& in) {
    Fake& o = h->obj;
    if (k == "cp") {
        auto* cp = o.as<ControlPoint>();
        cp->m_team = toki(next_tok(in));
        cp->m_isNeutral = toki(next_tok(in)) != 0;
        cp->m_takeOverCounter = tokf(next_tok(in));
        cp->m_takeOverChangePerSecond = tokf(next_tok(in));
        cp->m_allowCaptureByTeam[0] = toki(next_tok(in)) != 0;
        cp->m_allowCaptureByTeam[1] = toki(next_tok(in)) != 0;
        cp->m_currentFlagTeam = toki(next_tok(in));
        cp->m_capturingState = toki(next_tok(in));
    } else if (k == "target") {
        auto* t = o.as<TargetObject>();
        t->m_targetActive = toki(next_tok(in)) != 0;
        t->m_targetPlayerId = toki(next_tok(in));
        t->m_absoluteTransformation.m[12] = tokf(next_tok(in));
        t->m_absoluteTransformation.m[13] = tokf(next_tok(in));
        t->m_absoluteTransformation.m[14] = tokf(next_tok(in));
        t->m_parent = (toki(next_tok(in)) != 0) ? (IObject*)0x1 : 0;
    } else if (k == "item") {
        auto* it = o.as<Item>();
        it->m_ownerId = toki(next_tok(in));
        it->m_itemType = toki(next_tok(in));
        it->m_isEnabled = toki(next_tok(in)) != 0;
        it->m_team = toki(next_tok(in));
        it->m_absoluteTransformation.m[0] = 1.0f; it->m_absoluteTransformation.m[5] = 1.0f; it->m_absoluteTransformation.m[10] = 1.0f; it->m_absoluteTransformation.m[15] = 1.0f;
        it->m_absoluteTransformation.m[12] = tokf(next_tok(in));
        it->m_absoluteTransformation.m[13] = tokf(next_tok(in));
        it->m_absoluteTransformation.m[14] = tokf(next_tok(in));
        it->m_parent = (toki(next_tok(in)) != 0) ? (IObject*)0x1 : 0;
    } else if (k == "destroyable") {
        auto* a = &h->armor;
        a->hp = tokf(next_tok(in)); a->maxHit = tokf(next_tok(in)); a->maxWreck = tokf(next_tok(in));
        a->lastDir.x = tokf(next_tok(in)); a->lastDir.y = tokf(next_tok(in)); a->lastDir.z = tokf(next_tok(in));
        o.as<Object>()->m_armorComponent = reinterpret_cast<IArmorGLComp*>(&a->base.d);
    } else if (k == "trigger") {
        auto* t = o.as<TriggerableTarget>();
        t->m_state = toki(next_tok(in)); t->m_cyclesRemaining = toki(next_tok(in));
        t->m_current.x = tokf(next_tok(in)); t->m_current.y = tokf(next_tok(in)); t->m_current.z = tokf(next_tok(in));
        o.as<Object>()->m_parent = (toki(next_tok(in)) != 0) ? (IObject*)0x1 : 0;
    } else if (k == "rot") {
        auto* b = o.as<RotationalBundle>(); auto* tm = reinterpret_cast<RotationalBundleTemplate*>(h->templateObj.d);
        b->m_currentRotation.x = tokf(next_tok(in)); b->m_currentRotation.y = tokf(next_tok(in)); b->m_currentRotation.z = tokf(next_tok(in));
        b->m_currentRotationalSpeed.x = tokf(next_tok(in)); b->m_currentRotationalSpeed.y = tokf(next_tok(in)); b->m_currentRotationalSpeed.z = tokf(next_tok(in));
        b->m_excessInput.x = tokf(next_tok(in)); b->m_excessInput.y = tokf(next_tok(in)); b->m_excessInput.z = tokf(next_tok(in));
        b->m_rotationInput.z = tokf(next_tok(in));
        tm->m_maxSpeed.x = tokf(next_tok(in)); tm->m_maxSpeed.y = tokf(next_tok(in)); tm->m_maxSpeed.z = tokf(next_tok(in));
        tm->m_automaticReset = toki(next_tok(in)) != 0;
        tm->m_inputToYaw = (io::PlayerInputMap)toki(next_tok(in));
        tm->m_inputToPitch = (io::PlayerInputMap)toki(next_tok(in));
        tm->m_inputToRoll = (io::PlayerInputMap)toki(next_tok(in));
        tm->m_rememberExcessInput = toki(next_tok(in)) != 0;
        o.as<Object>()->m_template = reinterpret_cast<const IObjectTemplate*>(tm);
        b->m_excessInput.z = b->m_rotationInput.z;
    } else if (k == "engine") {
        auto* e = o.as<EngineBase>(); auto* tm = reinterpret_cast<EngineTemplate*>(h->templateObj.d);
        e->m_currentRotation.x = tokf(next_tok(in)); e->m_currentRotation.y = tokf(next_tok(in)); e->m_currentRotation.z = tokf(next_tok(in));
        e->m_currentRotationalSpeed.x = tokf(next_tok(in)); e->m_currentRotationalSpeed.y = tokf(next_tok(in)); e->m_currentRotationalSpeed.z = tokf(next_tok(in));
        e->m_gear = toki(next_tok(in)); e->m_engineRunning = toki(next_tok(in)) != 0; e->m_wrecked = toki(next_tok(in)) != 0;
        e->m_input = tokf(next_tok(in)); e->m_float1C8 = tokf(next_tok(in)); e->m_float1D4 = tokf(next_tok(in));
        e->m_currentAngle = tokf(next_tok(in)); e->m_soundInput = tokf(next_tok(in)); e->m_dword1EC = tokf(next_tok(in)); e->m_dword1F0 = toki(next_tok(in));
        e->m_dword204 = toki(next_tok(in)); e->m_byte208 = toki(next_tok(in)) != 0;
        e->m_rotationInput.z = tokf(next_tok(in));
        g_engine_type = toki(next_tok(in));
        tm->m_numberOfGears = toki(next_tok(in));
        tm->m_engineType = g_engine_type;
        tm->m_minRotation.x = tokf(next_tok(in)); tm->m_minRotation.y = tokf(next_tok(in)); tm->m_minRotation.z = tokf(next_tok(in));
        tm->m_maxRotation.x = tokf(next_tok(in)); tm->m_maxRotation.y = tokf(next_tok(in)); tm->m_maxRotation.z = tokf(next_tok(in));
        tm->m_maxSpeed.x = tokf(next_tok(in)); tm->m_maxSpeed.y = tokf(next_tok(in)); tm->m_maxSpeed.z = tokf(next_tok(in));
        tm->m_newCar2MinRpm = tokf(next_tok(in)); tm->m_newCar2MaxRpm = tokf(next_tok(in));
        g_max_angle = tokf(next_tok(in));
        e->m_template = tm;
        o.as<Object>()->m_template = reinterpret_cast<const IObjectTemplate*>(tm);
    } else if (k == "spring") {
        auto* sp = o.as<PhysicsSpring>();
        sp->m_deflection.x = 0; sp->m_deflection.y = 0; sp->m_deflection.z = 0; sp->m_wheelSpin = 0;
        o.as<Object>()->m_absoluteTransformation.m[12] = tokf(next_tok(in));
        o.as<Object>()->m_absoluteTransformation.m[13] = tokf(next_tok(in));
        o.as<Object>()->m_absoluteTransformation.m[14] = tokf(next_tok(in));
        bool flag = toki(next_tok(in)) != 0;
        g_grip = (unsigned char)toki(next_tok(in));
        g_engine_type = toki(next_tok(in));
        o.as<Object>()->m_physicsNode = reinterpret_cast<IPhysicsNode*>(&o.d);
        o.as<Object>()->m_responsePhysics = reinterpret_cast<IResponsePhysics*>(&h->springPhys.base.d);
        g_spring_engine = reinterpret_cast<IObject*>(&h->springEngine.d);
        (void)sp; (void)flag;
    } else if (k == "seat") {
        auto* p = &h->player;
        p->ducking = toki(next_tok(in)) != 0;
        int occKind = toki(next_tok(in));
        int child = toki(next_tok(in));
        int occupies = toki(next_tok(in));
        p->childActive = child != 0; p->occupies = occupies != 0;
        for (int s = 0; s < 3; ++s) {
            int n = toki(next_tok(in)); (void)n;
            p->weapons[s].clear();
            // Every four-bit weapon index must find a real entry rather than read past the vector.
            for (int i = 0; i < 16; ++i) p->weapons[s].push_back(reinterpret_cast<IObject*>((uintptr_t)(0x10000 + s * 0x100 + i)));
            p->active[s] = toki(next_tok(in));
        }
        int hasCam = toki(next_tok(in));
        p->cams.clear();
        if (hasCam) p->cams[0] = reinterpret_cast<ICameraObject*>(0x1);
        if (occKind == 1 && g_item_holder) {
            p->occupant = reinterpret_cast<IObject*>(&g_item_holder->obj.d);
        } else {
            // A seated child always has an occupant to hand its state to; give the wrapper branch a real one.
            Holder* ih = make_kind("item");
            reinterpret_cast<Object*>(&ih->obj.d)->m_networkable = ih->net;
            ih->net->setNetworkableInfo(reinterpret_cast<INetworkableInfo*>(&ih->infoObj.d));
            ih->infoObj.slot(0x48, (void*)&info_getMode);
            ih->net->init(&ih->obj.d);
            g_item_net = ih->net;
            p->occupant = reinterpret_cast<IObject*>(&ih->obj.d);
        }
    } else if (k == "proj") {
        auto* pr = o.as<GenericProjectile>(); auto* obj = o.as<Object>();
        obj->m_absoluteTransformation.m[0] = 1; obj->m_absoluteTransformation.m[5] = 1; obj->m_absoluteTransformation.m[10] = 1; obj->m_absoluteTransformation.m[15] = 1;
        obj->m_absoluteTransformation.m[12] = tokf(next_tok(in)); obj->m_absoluteTransformation.m[13] = tokf(next_tok(in)); obj->m_absoluteTransformation.m[14] = tokf(next_tok(in));
        obj->m_parent = (toki(next_tok(in)) != 0) ? (IObject*)0x1 : 0;
        g_proj_detonate_flag = toki(next_tok(in));
        pr->m_dword1C4 = toki(next_tok(in));
        pr->m_vector1CC.x = tokf(next_tok(in)); pr->m_vector1CC.y = tokf(next_tok(in)); pr->m_vector1CC.z = tokf(next_tok(in));
        pr->m_tick1C8 = toki(next_tok(in));
        h->armor.hp = tokf(next_tok(in));
        h->armor.maxHit = tokf(next_tok(in)); h->armor.maxWreck = tokf(next_tok(in)); h->armor.lastDir = vec3(0,0,0);
        obj->m_armorComponent = reinterpret_cast<IArmorGLComp*>(&h->armor.base.d);
        h->armor.base.slot(0x70, (void*)&armor_setHp); h->armor.base.slot(0x78, (void*)&armor_getHp);
        h->armor.base.slot(0x108, (void*)&armor_maxHit); h->armor.base.slot(0x110, (void*)&armor_maxWreck);
        h->armor.base.slot(0x178, (void*)&armor_setLast); h->armor.base.slot(0x180, (void*)&armor_getLast);
        obj->m_physicsNode = reinterpret_cast<IPhysicsNode*>(&h->phys.base.d);
        h->phys.base.slot(0x268, (void*)&phys_getMobile); h->phys.base.slot(0xd0, (void*)&phys_setSpeed);
        h->phys.base.slot(0xd8, (void*)&phys_zero); h->phys.base.slot(0xf0, (void*)&phys_zero);
        h->phys.base.slot(0xf8, (void*)&phys_zero); h->phys.base.slot(0x100, (void*)&phys_zero); h->phys.base.slot(0x108, (void*)&phys_zero);
        h->phys.base.slot(0x1c, (void*)&phys_getEnabled); h->phys.base.slot(0x208, (void*)&phys_getSeparate);
        h->phys.mobile = toki(next_tok(in)) != 0;
        (void)obj;
    }
}

static Holder* g_cur = 0;
static std::string g_kind;

static void do_predict(Holder* h, const std::string& k, float t) {
    if (k == "rot") static_cast<RotationalBundleNetworkable*>(h->net)->predict(t);
    else if (k == "engine") static_cast<EngineNetworkable*>(h->net)->predict(t);
    else if (k == "proj") static_cast<GenericProjectileNetworkable*>(h->net)->predict(t);
    else if (k == "seat") static_cast<PlayerControlObjectNetworkable*>(h->net)->predict(t);
    else if (k == "cp") static_cast<ControlPointNetworkable*>(h->net)->predict(t);
    else if (k == "target") static_cast<TargetObjectNetworkable*>(h->net)->predict(t);
    else if (k == "item") static_cast<ItemNetworkable*>(h->net)->predict(t);
    else if (k == "destroyable") static_cast<DestroyableObjectNetworkable*>(h->net)->predict(t);
    else if (k == "trigger") static_cast<TriggerableTargetNetworkable*>(h->net)->predict(t);
    else if (k == "spring") static_cast<SpringNetworkable*>(h->net)->predict(t);
    else if (k == "kit") static_cast<KitNetworkable*>(h->net)->predict(t);
}

static int hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return 0;
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, NULL, _IONBF, 0);
    networkManager = reinterpret_cast<NetworkManager*>(nm_buf);
    std::ifstream script(argv[argc - 1]);
    std::string line;
    while (std::getline(script, line)) {
        std::istringstream in(line);
        std::string op; in >> op;
        if (op.empty()) continue;
        if (op == "new") {
            reset_all();
            std::string kind; in >> kind;
            g_kind = kind;
            g_cur = make_kind(kind);
            Object* o = reinterpret_cast<Object*>(&g_cur->obj.d);
            o->m_networkable = static_cast<INetworkable*>(g_cur->net);
            g_cur->net->setNetworkableInfo(reinterpret_cast<INetworkableInfo*>(&g_cur->infoObj.d));
            g_cur->infoObj.slot(0x48, (void*)&info_getMode);
            if (kind == "item") { g_item_holder = g_cur; g_item_net = static_cast<INetworkable*>(g_cur->net); }
            if (kind == "seat") { g_seat_holder = g_cur; }
            std::printf("ok new %s\n", kind.c_str());
        } else if (op == "setup") {
            std::string kind; in >> kind; g_kind = kind;
            setup_holder(g_cur, kind, in);
            std::printf("ok setup %s\n", kind.c_str());
        } else if (op == "init") {
            std::string kind; in >> kind;
            void* initObj = kind == "seat" ? (void*)&g_cur->player.base.d : (void*)&g_cur->obj.d;
            g_cur->net->init(initObj);
            print_holder(g_cur, kind);
        } else if (op == "read") {
            std::string kind; in >> kind; g_kind = kind;
            float time = unf((unsigned)strtoul(next_tok(in).c_str(), 0, 10));
            bool ghost = toki(next_tok(in)) != 0;
            std::string hex = next_tok(in);
            int precision = toki(next_tok(in));
            WorldPref::mTickCount = (unsigned)toki(next_tok(in));
            g_mode = toki(next_tok(in));
            g_interp = tokf(next_tok(in));
            g_extrap = tokf(next_tok(in));
            networkManager->setInterpolationTime((int)g_interp);
            networkManager->setExtrapolationTime((int)g_extrap);
            float cx = tokf(next_tok(in)); float cy = tokf(next_tok(in)); float cz = tokf(next_tok(in)); Vec3 comp = vec3(cx, cy, cz);
            unsigned char bytes[256]; std::memset(bytes, 0, sizeof(bytes));
            unsigned len = 0;
            if (hex != "-") {
                len = (unsigned)(hex.size() / 2);
                if (len > sizeof(bytes)) len = sizeof(bytes);
                for (unsigned i = 0; i < len; ++i) bytes[i] = (unsigned char)((hexval(hex[2*i]) << 4) | hexval(hex[2*i+1]));
            }
            io::BitStream bs(bytes, sizeof(bytes));
            bs.setData(bytes, len == 0 ? 1 : len);
            bs.setCompressionVector(comp);
            g_cur->net->setNetUpdate(bs, time, ghost, 0, precision);
            print_holder(g_cur, kind);
        } else if (op == "predict") {
            std::string kind; in >> kind; g_kind = kind;
            float time = unf((unsigned)strtoul(next_tok(in).c_str(), 0, 10));
            g_mode = toki(next_tok(in));
            g_interp = tokf(next_tok(in));
            g_extrap = tokf(next_tok(in));
            networkManager->setInterpolationTime((int)g_interp);
            networkManager->setExtrapolationTime((int)g_extrap);
            WorldPref::mTickCount = (unsigned)toki(next_tok(in));
            do_predict(g_cur, kind, time);
            print_holder(g_cur, kind);
        } else if (op == "print") {
            std::string kind; in >> kind;
            print_holder(g_cur, kind);
        }
    }
    reset_all();
    return 0;
}
