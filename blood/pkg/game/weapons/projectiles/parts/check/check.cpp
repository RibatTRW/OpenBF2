// Plays a script of calls on the game's own projectile components and prints their state after each call.
// The Blood side (check_parts.blood) plays the same script and must print the same lines.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <list>
#include <sstream>
#include <string>
#include <vector>
#include "Core/Ids.h"
#include "Core/System.h"
#include "Physics/BasicPhysicsSystem.h"
#include "Scene/Object/ObjectTypes/Base/ObjectTemplateManager.h"
#include "Physics/IPhysicsNode.h"
#include "Physics/Material.h"
#include "Physics/MaterialManager.h"
#include "Physics/PhysicsNodeManager.h"
#include "Physics/ResponsePhysicsManager.h"
#include "Game/Objects/IObject.h"
#include "Game/Objects/Object.h"
#include "Game/Objects/ObjectLayoutAccess.h"
#include "Game/Objects/Base/SimpleObjectTemplate.h"
#include "Game/IGameLogic.h"
#include "Game/Objects/Projectiles/GenericProjectile.h"
#include "Game/Objects/Projectiles/GenericProjectileTemplate.h"
#include "Game/Objects/Projectiles/ProjectileCompTemplates.h"
#include "Game/Objects/Projectiles/CollisionComponents/DefaultCollisionComp.h"
#include "Game/Objects/Projectiles/CollisionComponents/StickyCollisionComp.h"
#include "Game/Objects/Projectiles/CollisionComponents/ReplenishCollisionComp.h"
#include "Game/Objects/Projectiles/CollisionComponents/ResurrectCollisionComp.h"
#include "Game/Objects/Projectiles/DetonationComponents/DefaultDetonationComp.h"
#include "Game/Objects/Projectiles/DetonationComponents/ReplenishDetonationComp.h"
#include "Game/Objects/Projectiles/FollowComponents/DefaultFollowComp.h"
#include "Game/Objects/Projectiles/FollowComponents/PreDestinedFollowComp.h"
#include "Game/Objects/Projectiles/SeekComponents/FixedTargetComp.h"
#include "Game/Objects/Projectiles/SeekComponents/SeekClosestTargetComp.h"
#include "Game/Objects/Projectiles/RicochetComponents/DefaultRicochetComp.h"
#include "Game/Objects/Projectiles/PenetrateComponents/DefaultPenetrateComp.h"
#include "fake_node.h"
using namespace dice::hfe;
using namespace dice::hfe::world;
using partscheck::FakeNode;
namespace dice { namespace hfe { namespace world {
extern IBase* materialManager;
extern ObjectManager* objectManager;
extern PhysicsNodeManager* physicsNodeManager;
extern ObjectTemplateManager* objectTemplateManager;
extern ResponsePhysicsManager* responsePhysicsManager;
extern IBase* heightmapCluster;
} } }

namespace dice { namespace hfe { bool isDedicated() { return false; } } }

static long nothing() { return 0; }
static double zeroDouble() { return 0.0; }
static long retOne() { return 1; }

struct FakeManager : public IPhysicsNodeManager {
    std::list<IPhysicsNode*> nodes;
    int refs = 1;
    std::string props;
    virtual void addRef() { ++refs; }
    virtual int getRef() { return refs; }
    virtual int release() { return --refs; }
    virtual void* queryInterface(unsigned int) const { return const_cast<FakeManager*>(this); }
    virtual std::list<IPhysicsNode*>& getPhysicsNodeList() { return nodes; }
    virtual void addPhysicsNode(IPhysicsNode* n) { nodes.push_back(n); }
    virtual void removePhysicsNode(IPhysicsNode* n) { nodes.remove(n); }
    virtual void update(float, int, IPhysicsNode*) {}
    virtual void postFrameUpdate() {}
    virtual std::string listProperties() { return props; }
    virtual int getUpdateCount() { return 0; }
};

struct HolderKind : public SimpleObjectTemplate {
    unsigned int id;
    explicit HolderKind(unsigned int n) : id(n) {}
    unsigned int getClassID() const override { return id; }
};

struct Target {
    Object* object = 0;
    FakeNode* node = 0;
};
struct Inst {
    GenericProjectile* p = 0;
    GenericProjectileTemplate* tpl = 0;
    FakeNode* node = 0;
    // variants: 0 none, 1 default/fixed, 2 sticky/closest/replenish, 3 replenish/predestined, 4 resurrect
    DefaultCollisionComp* colDef = 0; StickyCollisionComp* colSticky = 0;
    ReplenishCollisionComp* colRep = 0; ResurrectCollisionComp* colRes = 0;
    int colKind = 0;
    DefaultDetonationComp* detDef = 0; ReplenishDetonationComp* detRep = 0; int detKind = 0;
    DefaultFollowComp* folDef = 0; PreDestinedFollowComp* folPre = 0; int folKind = 0;
    FixedTargetComp* seekFix = 0; SeekClosestTargetComp* seekClo = 0; int seekKind = 0;
    DefaultRicochetComp* ric = 0; DefaultPenetrateComp* pen = 0;
    DefaultCollisionCompTemplate* colDefT = 0; StickyCollisionCompTemplate* colStickyT = 0;
    ReplenishCollisionCompTemplate* colRepT = 0; ResurrectCollisionCompTemplate* colResT = 0;
    DefaultDetonationCompTemplate* detDefT = 0; ReplenishDetonationCompTemplate* detRepT = 0;
    DefaultFollowCompTemplate* folDefT = 0; PreDestinedFollowCompTemplate* folPreT = 0;
    FixedTargetCompTemplate* seekFixT = 0; SeekClosestTargetCompTemplate* seekCloT = 0;
    DefaultRicochetCompTemplate* ricT = 0; DefaultPenetrateCompTemplate* penT = 0;
};

static std::vector<Inst> insts;
static std::vector<Target> targets;
static unsigned bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }
static float num(const char* s) { return (float)std::strtod(s, 0); }
static unsigned unum(const char* s) { return (unsigned)std::strtoul(s, 0, 10); }
static int snum(const char* s) { return (int)std::strtol(s, 0, 10); }

static int indexOf(IObject* o) {
    if (!o) return -1;
    for (size_t i = 0; i < targets.size(); ++i) if (targets[i].object == o) return (int)i;
    return -2;
}
static int weakIndex(const WeakPtr<IObject>& w) { return indexOf(w.get()); }

static void showVec(const Vec3& v) {
    std::printf(" %u %u %u", bits(v.x), bits(v.y), bits(v.z));
}
static void show(const char* what, const char* extra) {
    std::printf("%s%s", what, extra);
    for (size_t i = 0; i < insts.size(); ++i) {
        Inst& in = insts[i];
        GenericProjectile* p = in.p;
        Vec3 pos = p->getAbsolutePosition();
        Vec3 sp = in.node->getPositionalSpeed();
        std::printf(" | P%zu", i);
        showVec(pos); showVec(sp);
        std::printf(" %u", bits(p->m_damage));
        showVec(p->m_startPos);
        std::printf(" %d %u %u %u", p->m_dword1BC, bits(p->getWorldLaunchTime()), 0u, bits(p->m_exactLaunchTime));
        {
            const Mat4& tr = p->getAbsoluteTransformation();
            std::printf(" mat=");
            for (int k = 0; k < 16; ++k) std::printf("%s%u", k ? "," : "", bits(tr.m[k]));
        }
        if (in.colKind) {
            std::printf(" col=%d", in.colKind);
            if (in.colKind == 1) {
                std::printf(" b=%d e=%d h=%d", in.colDef->m_template->getIsBouncing() ? 1 : 0,
                            in.colDef->m_template->getHasCollisionEffect() ? 1 : 0, in.colDef->m_collisionHandled ? 1 : 0);
            } else if (in.colKind == 2) {
                std::printf(" host=%d pend=%d phys=%d ang=%u ter=%d sta=%d veh=%d b=%d e=%d", weakIndex(in.colSticky->m_hostHandle),
                    in.colSticky->m_pendingStick ? 1 : 0, in.colSticky->m_physicsDisabled ? 1 : 0,
                    bits(in.colSticky->m_template->getMaxStickAngle()), in.colSticky->m_template->getStickToTerrain() ? 1 : 0,
                    in.colSticky->m_template->getStickToStaticObjects() ? 1 : 0, in.colSticky->m_template->getStickToVehicles() ? 1 : 0,
                    in.colSticky->m_template->getIsBouncing() ? 1 : 0, in.colSticky->m_template->getHasCollisionEffect() ? 1 : 0);
                const Mat4& t = in.colSticky->m_stickTransform;
                std::printf(" tr="); for (int k = 0; k < 16; ++k) std::printf("%s%u", k ? "," : "", bits(t.m[k]));
            } else if (in.colKind == 3) {
                std::printf(" rt=%d rs=%u b=%d e=%d", (int)in.colRep->m_template->getReplenishingType(),
                            bits(in.colRep->m_template->getReplenishingStrength()),
                            in.colRep->m_template->getIsBouncing() ? 1 : 0, in.colRep->m_template->getHasCollisionEffect() ? 1 : 0);
            } else if (in.colKind == 4) {
                std::printf(" rd=%u rh=%u b=%d e=%d", bits(in.colRes->m_template->getResurrectDamage()),
                            bits(in.colRes->m_template->getRestoreHP()),
                            in.colRes->m_template->getIsBouncing() ? 1 : 0, in.colRes->m_template->getHasCollisionEffect() ? 1 : 0);
            }
        }
        if (in.detKind) {
            DefaultDetonationComp* d = in.detKind == 1 ? in.detDef : static_cast<DefaultDetonationComp*>(in.detRep);
            std::printf(" det=%d done=%d tgt=%d poll=%u f28=%u b2c=%d until=%u", in.detKind, d->m_detonate ? 1 : 0,
                        weakIndex(d->m_targetHandle), bits(d->m_pollTimer), bits(d->m_float28), d->m_byte2C ? 1 : 0,
                        bits(d->m_timeUntilCanDetonate));
            if (in.detKind == 2) {
                std::printf(" rtarget=%d rtick=%u rstr=%u rtype=%d",
                            weakIndex(in.detRep->m_replenishTarget), in.detRep->m_replenishTick,
                            bits(in.detRep->m_template->getReplenishingStrength()), (int)in.detRep->m_template->getReplenishingType());
            }
        }
        if (in.folKind) {
            if (in.folKind == 1) {
                std::printf(" fol=1 yaw=%u pitch=%u tgt=%d delay=%u init=%u first=%d prev=", bits(in.folDef->m_yawTurn),
                    bits(in.folDef->m_pitchTurn), weakIndex(in.folDef->m_targetObject), in.folDef->m_delayTick,
                    bits(in.folDef->m_initialSpeedMagnitude), in.folDef->m_firstFollow ? 1 : 0);
                showVec(in.folDef->m_previousSpeed);
                std::printf(" term=%d kill=%d", in.folDef->m_terminal ? 1 : 0, in.folDef->m_killDistanceReached ? 1 : 0);
            } else {
                std::printf(" fol=2 tgt=%d delay=%u first=%d ls=", weakIndex(in.folPre->m_targetObject), in.folPre->m_delayTick,
                            in.folPre->m_firstFollow ? 1 : 0);
                showVec(in.folPre->m_launchSpeed);
                std::printf(" lwt=%u pts=%zu cnt=%d", bits(in.folPre->m_launchWorldTime), in.folPre->m_debugPoints.size(), in.folPre->m_debugPointCounter);
            }
        }
        if (in.seekKind) {
            if (in.seekKind == 1) {
                std::printf(" seek=1 tgt=%d delay=%d dist=%u ang=%u type=%d", weakIndex(in.seekFix->m_targetObject),
                    in.seekFix->getTrackingDelayTick(), bits(in.seekFix->getMaxTargetDistance()), bits(in.seekFix->getMaxTargetAngle()),
                    (int)in.seekFix->getTargetType());
            } else {
                std::printf(" seek=2 tgt=%d lock=%d pend=%d forced=%d pveh=%d start=%u ign=%u delay=%d", weakIndex(in.seekClo->m_targetObject),
                    weakIndex(in.seekClo->m_lockedVehicle), in.seekClo->m_reLockPending ? 1 : 0, in.seekClo->m_forcedTarget ? 1 : 0,
                    weakIndex(in.seekClo->m_pendingVehicle), in.seekClo->m_reLockStartTick, bits(in.seekClo->m_ignoreFriendlyElapsed),
                    in.seekClo->getTrackingDelayTick());
            }
        }
    }
    std::printf("\n");
}

static Inst& at(int i) { return insts[i]; }
static IObject* targetAt(int i) { return (i >= 0 && i < (int)targets.size()) ? (IObject*)targets[i].object : 0; }

static void makeProjectile(int idx, float dmg, float minDmg, float from, float to, float life, int launchTick, float launchTime, float exact) {
    if ((int)insts.size() <= idx) insts.resize(idx + 1);
    Inst in;
    in.tpl = new GenericProjectileTemplate();
    in.tpl->setName(std::string("test_shell"));
    in.tpl->m_projectileDamage = dmg;
    in.tpl->m_minDamage = minDmg;
    in.tpl->m_distToStartLoseDamage = from;
    in.tpl->m_distToMinDamage = to;
    in.tpl->m_timeToRemoveTK = 0.0f;
    in.tpl->m_hasOnTimeEffect = 0;
    in.tpl->m_field204 = 0.5f;
    in.tpl->m_material = 0;
    in.tpl->m_field198 = 0;
    in.tpl->m_timeToLive = RandomDistribution();
    in.tpl->m_timeToLive.value = 3.0f;
    in.p = new GenericProjectile(in.tpl);
    in.node = new partscheck::FakeNode();
    in.node->setObject(in.p);
    object_detail::LayoutAccess::physicsNode(in.p) = in.node;
    in.p->m_dword1BC = launchTick;
    in.p->m_worldLaunchTime = launchTime;
    in.p->m_exactLaunchTime = exact;
    in.p->m_damage = dmg;
    in.p->m_localPredict = true;
    in.p->m_startPos = in.p->getAbsolutePosition();
    insts[idx] = in;
}

static void attachCollision(Inst& in, const char* variant) {
    if (!std::strcmp(variant, "default")) {
        in.colKind = 1; in.colDefT = new DefaultCollisionCompTemplate();
        in.colDef = new DefaultCollisionComp(in.colDefT); in.colDef->setObject(in.p); in.colDef->init(in.p);
    } else if (!std::strcmp(variant, "sticky")) {
        in.colKind = 2; in.colStickyT = new StickyCollisionCompTemplate();
        in.colSticky = new StickyCollisionComp(in.colStickyT); in.colSticky->setObject(in.p); in.colSticky->init(in.p);
    } else if (!std::strcmp(variant, "replenish")) {
        in.colKind = 3; in.colRepT = new ReplenishCollisionCompTemplate();
        in.colRep = new ReplenishCollisionComp(in.colRepT); in.colRep->setObject(in.p); in.colRep->init(in.p);
    } else if (!std::strcmp(variant, "resurrect")) {
        in.colKind = 4; in.colResT = new ResurrectCollisionCompTemplate();
        in.colRes = new ResurrectCollisionComp(in.colResT); in.colRes->setObject(in.p); in.colRes->init(in.p);
    }
}
static void attachDetonation(Inst& in, const char* variant) {
    if (!std::strcmp(variant, "default")) {
        in.detKind = 1; in.detDefT = new DefaultDetonationCompTemplate();
        in.detDef = new DefaultDetonationComp(in.detDefT); in.detDef->setObject(in.p); in.detDef->init(in.p);
    } else {
        in.detKind = 2; in.detRepT = new ReplenishDetonationCompTemplate();
        in.detRep = new ReplenishDetonationComp(in.detRepT); in.detRep->setObject(in.p); in.detRep->init(in.p);
    }
}
static void attachFollow(Inst& in, const char* variant) {
    if (!std::strcmp(variant, "default")) {
        in.folKind = 1; in.folDefT = new DefaultFollowCompTemplate();
        in.folDef = new DefaultFollowComp(in.folDefT); in.folDef->setObject(in.p); in.folDef->init(in.p);
    } else {
        in.folKind = 2; in.folPreT = new PreDestinedFollowCompTemplate();
        in.folPre = new PreDestinedFollowComp(in.folPreT); in.folPre->setObject(in.p); in.folPre->init(in.p);
    }
}
static void attachSeek(Inst& in, const char* variant) {
    if (!std::strcmp(variant, "fixed")) {
        in.seekKind = 1; in.seekFixT = new FixedTargetCompTemplate();
        in.seekFix = new FixedTargetComp(in.seekFixT); in.seekFix->setObject(in.p); in.seekFix->init(in.p);
    } else {
        in.seekKind = 2; in.seekCloT = new SeekClosestTargetCompTemplate();
        in.seekClo = new SeekClosestTargetComp(in.seekCloT); in.seekClo->setObject(in.p); in.seekClo->init(in.p);
    }
}

int main(int, char** argv) {
    static void* table[512]; for (void*& t : table) t = reinterpret_cast<void*>(&nothing);
    static void* manager[1024]; manager[0] = table;
    static void* retTable[512]; for (void*& t : retTable) t = reinterpret_cast<void*>(&retOne);
    retTable[63] = reinterpret_cast<void*>(&nothing);
    retTable[174] = reinterpret_cast<void*>(&nothing);
    retTable[111] = reinterpret_cast<void*>(&nothing);
    static void* logic[1024]; logic[0] = retTable;
    Object::mObjectManager = reinterpret_cast<ObjectManager*>(manager);
    objectManager = reinterpret_cast<ObjectManager*>(manager);
    responsePhysicsManager = reinterpret_cast<ResponsePhysicsManager*>(manager);
    objectTemplateManager = reinterpret_cast<ObjectTemplateManager*>(manager);
    dice::hfe::gameLogic = reinterpret_cast<IGameLogic*>(logic);
    static void* sysTable[64]; for (void*& t : sysTable) t = reinterpret_cast<void*>(&nothing);
    sysTable[3] = reinterpret_cast<void*>(&zeroDouble);
    static void* sysObj[4]; sysObj[0] = sysTable;
    dice::hfe::g_system = reinterpret_cast<System*>(sysObj);
    static void* physTable[32]; for (void*& t : physTable) t = reinterpret_cast<void*>(&nothing);
    physTable[8] = reinterpret_cast<void*>(&zeroDouble);
    static void* physObj[4]; physObj[0] = physTable;
    basicPhysicsSystem = reinterpret_cast<IBase*>(physObj);
    static void* hmTable[64]; for (void*& t : hmTable) t = reinterpret_cast<void*>(&nothing);
    hmTable[39] = reinterpret_cast<void*>(&zeroDouble);
    static void* hmObj[4]; hmObj[0] = hmTable;
    dice::hfe::world::heightmapCluster = reinterpret_cast<IBase*>(hmObj);
    static FakeManager physicsManager;
    physicsNodeManager = reinterpret_cast<PhysicsNodeManager*>(&physicsManager);
    MaterialManager* mm = new MaterialManager();
    materialManager = mm;
    Material* m0 = mm->createMaterial("default"); (void)m0;
    Material* m1 = mm->createMaterial("water"); m1->setHasWaterPhysics(true); m1->setDamageLoss(0.5f); m1->setMinDamageLoss(0.1f); m1->setMaxDamageLoss(0.5f); m1->setPenetrationDeviation(0.1f);
    Material* m2 = mm->createMaterial("rock"); m2->setDamageLoss(0.7f); m2->setMinDamageLoss(0.2f); m2->setMaxDamageLoss(0.6f); m2->setPenetrationDeviation(0.2f);
    Material* m3 = mm->createMaterial("wire"); m3->setDamageLoss(0.4f); m3->setMinDamageLoss(0.1f); m3->setMaxDamageLoss(0.3f); m3->setIsOneSided(true);

    std::ifstream f(argv[1]);
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        std::istringstream in(line);
        std::string op; in >> op;
        if (op == "new") { insts.clear(); targets.clear(); WorldPref::resetTickCount(0); continue; }
        if (op == "tick") { unsigned n; in >> n; WorldPref::resetTickCount(n); continue; }
        if (op == "target") {
            int j, cls; std::string x, y, z; in >> j >> cls >> x >> y >> z;
            while ((int)targets.size() <= j) targets.push_back(Target());
            Target t; t.object = new Object(new HolderKind(cls));
            t.object->setAbsolutePosition(Vec3{num(x.c_str()), num(y.c_str()), num(z.c_str())});
            t.node = new partscheck::FakeNode(); t.node->setObject(t.object);
            object_detail::LayoutAccess::physicsNode(t.object) = t.node;
            t.node->setAbsolutePosition(t.object->getAbsolutePosition());
            targets[j] = t; continue;
        }
        if (op == "proj") {
            int idx, lt; std::string d, mn, fr, to, life, ltime, ex; in >> idx >> d >> mn >> fr >> to >> life >> lt >> ltime >> ex;
            makeProjectile(idx, num(d.c_str()), num(mn.c_str()), num(fr.c_str()), num(to.c_str()), num(life.c_str()), lt, num(ltime.c_str()), num(ex.c_str()));
            continue;
        }
        int i; in >> i; Inst& in0 = at(i);
        char out[256] = "";
#define SAY(...) std::snprintf(out, sizeof out, __VA_ARGS__)
        if (op == "pos") { std::string x,y,z; in >> x >> y >> z; in0.p->setAbsolutePosition(Vec3{num(x.c_str()), num(y.c_str()), num(z.c_str())}); in0.node->setAbsolutePosition(in0.p->getAbsolutePosition()); continue; }
        if (op == "speed") { std::string x,y,z; in >> x >> y >> z; in0.node->setPositionalSpeed(Vec3{num(x.c_str()), num(y.c_str()), num(z.c_str())}); continue; }
        if (op == "start") { std::string x,y,z; in >> x >> y >> z; in0.p->m_startPos = Vec3{num(x.c_str()), num(y.c_str()), num(z.c_str())}; continue; }
        if (op == "damage") { std::string v; in >> v; in0.p->m_damage = num(v.c_str()); continue; }
        if (op == "launch") { int lt; std::string t, e; in >> lt >> t >> e; in0.p->m_dword1BC = lt; in0.p->m_worldLaunchTime = num(t.c_str()); in0.p->m_exactLaunchTime = num(e.c_str()); continue; }
        if (op == "part") {
            std::string kind, variant; in >> kind >> variant;
            if (kind == "collision") {
                attachCollision(in0, variant.c_str());
                if (variant == "sticky") in0.colStickyT->setMaxStickAngle(60.0f);
            } else if (kind == "detonation") attachDetonation(in0, variant.c_str());
            else if (kind == "follow") attachFollow(in0, variant.c_str());
            else if (kind == "seek") attachSeek(in0, variant.c_str());
            else if (kind == "ricochet") { in0.ricT = new DefaultRicochetCompTemplate(); in0.ric = new DefaultRicochetComp(in0.ricT); in0.ric->setObject(in0.p); in0.ric->init(in0.p); in0.p->m_ricochetComp = in0.ric; }
            else if (kind == "penetrate") { in0.penT = new DefaultPenetrateCompTemplate(); in0.pen = new DefaultPenetrateComp(in0.penT); in0.pen->setObject(in0.p); in0.pen->init(in0.p); in0.p->m_penetrateComp = in0.pen; }
            continue;
        }
        if (op == "cfg") {
            std::string name, val; in >> name >> val; float v = num(val.c_str());
            DefaultDetonationCompTemplate* dt = in0.detKind == 2 ? static_cast<DefaultDetonationCompTemplate*>(in0.detRepT) : in0.detDefT;
            if (name == "targetdist") { if (dt) dt->setDetonateDistanceToTarget(v); }
            else if (name == "trigger") { if (dt) dt->setTriggerRadius(v); }
            else if (name == "until") { if (in0.detKind == 1) in0.detDef->m_timeUntilCanDetonate = v; else if (in0.detKind == 2) static_cast<DefaultDetonationComp*>(in0.detRep)->m_timeUntilCanDetonate = v; }
            else if (name == "triggertime") { if (dt) dt->setTriggerTime(v); }
            else if (name == "ftrigger") { if (in0.detKind == 1) in0.detDef->m_float28 = v; else if (in0.detKind == 2) static_cast<DefaultDetonationComp*>(in0.detRep)->m_float28 = v; }
            else if (name == "maxangle") { if (in0.colStickyT) in0.colStickyT->setMaxStickAngle(v); }
            else if (name == "stickterrain") { if (in0.colStickyT) in0.colStickyT->setStickToTerrain(v != 0); }
            else if (name == "stickstatic") { if (in0.colStickyT) in0.colStickyT->setStickToStaticObjects(v != 0); }
            else if (name == "stickveh") { if (in0.colStickyT) in0.colStickyT->setStickToVehicles(v != 0); }
            else if (name == "bounce") { if (in0.colDefT) in0.colDefT->setIsBouncing(v != 0); if (in0.colStickyT) in0.colStickyT->setIsBouncing(v != 0); if (in0.colRepT) in0.colRepT->setIsBouncing(v != 0); if (in0.colResT) in0.colResT->setIsBouncing(v != 0); }
            else if (name == "reptype") { if (in0.colRepT) in0.colRepT->setReplenishingType((ReplenishingType)(int)v); }
            else if (name == "repstr") { if (in0.colRepT) in0.colRepT->setReplenishingStrength(v); }
            else if (name == "resdmg") { if (in0.colResT) in0.colResT->setResurrectDamage(v); }
            else if (name == "restore") { if (in0.colResT) in0.colResT->setRestoreHP(v); }
            else if (name == "maxyaw") { if (in0.folDefT) in0.folDefT->setMaxYaw(v); }
            else if (name == "maxpitch") { if (in0.folDefT) in0.folDefT->setMaxPitch(v); }
            else if (name == "delay") { if (in0.seekFixT) in0.seekFixT->m_trackingDelayTick=(int)v; if (in0.seekCloT) in0.seekCloT->m_trackingDelayTick=(int)v; }
            else if (name == "dist") { if (in0.seekCloT) in0.seekCloT->setMaxTargetDistance(v); }
            else if (name == "tt") { if (in0.seekFixT) in0.seekFixT->m_targetType=(TargetType)(int)v; if (in0.seekCloT) in0.seekCloT->setTargetType((TargetType)(int)v); }
            else if (name == "ang") { if (in0.seekCloT) in0.seekCloT->m_maxAngleLock=v*0.017453292f32; }
            else if (name == "rldelay") { if (in0.seekCloT) in0.seekCloT->m_reLockDelayTick=(int)v; }
            else if (name == "canwater") { if (in0.penT) in0.penT->setAllowLiquidPenetration(v != 0); }
            else if (name == "cansolid") { if (in0.penT) in0.penT->setAllowSolidPenetration(v != 0); }
            continue;
        }
        // calls
        if (op == "hit") {
            int ti, mat; std::string s1,s2,s3,n1,n2,n3,o1,o2,o3; in >> ti >> s1>>s2>>s3>>n1>>n2>>n3>>o1>>o2>>o3 >> mat;
            IObject* tgt = targetAt(ti);
            Vec3 sp{num(s1.c_str()),num(s2.c_str()),num(s3.c_str())};
            Vec3 nm{num(n1.c_str()),num(n2.c_str()),num(n3.c_str())};
            Vec3 of{num(o1.c_str()),num(o2.c_str()),num(o3.c_str())};
            bool yes = false;
            if (in0.colKind == 1) yes = in0.colDef->handleCollision(tgt, sp, nm, of, mat, 0, -1, 0, 0);
            else if (in0.colKind == 2) yes = in0.colSticky->handleCollision(tgt, sp, nm, of, mat, 0, -1, 0, 0);
            else if (in0.colKind == 3) yes = in0.colRep->handleCollision(tgt, sp, nm, of, mat, 0, -1, 0, 0);
            else if (in0.colKind == 4) yes = in0.colRes->handleCollision(tgt, sp, nm, of, mat, 0, -1, 0, 0);
            SAY("%d", yes ? 1 : 0);
        } else if (op == "ctype") { int mat; in >> mat; int r = 0; if (in0.colKind == 1) r = in0.colDef->getDefaultCollisionType(mat); else if (in0.colKind == 2) r = in0.colSticky->getDefaultCollisionType(mat); else if (in0.colKind == 3) r = in0.colRep->getDefaultCollisionType(mat); else if (in0.colKind == 4) r = in0.colRes->getDefaultCollisionType(mat); SAY("%d", r);
        } else if (op == "bounces") { bool r = false; if (in0.colKind == 1) r = in0.colDef->getIsBouncing(); else if (in0.colKind == 2) r = in0.colSticky->getIsBouncing(); else if (in0.colKind == 3) r = in0.colRep->getIsBouncing(); else if (in0.colKind == 4) r = in0.colRes->getIsBouncing(); SAY("%d", r ? 1 : 0);
        } else if (op == "cupdate") { std::string d; in >> d; float dt = num(d.c_str()); if (in0.colKind == 1) in0.colDef->updateComponent(dt, 0); else if (in0.colKind == 2) in0.colSticky->updateComponent(dt, 0); else if (in0.colKind == 3) in0.colRep->updateComponent(dt, 0); else if (in0.colKind == 4) in0.colRes->updateComponent(dt, 0); }
        else if (op == "cactivate") { if (in0.colKind == 1) in0.colDef->activate(); else if (in0.colKind == 2) in0.colSticky->activate(); else if (in0.colKind == 3) in0.colRep->activate(); else if (in0.colKind == 4) in0.colRes->activate(); }
        else if (op == "creset") { int b; in >> b; if (in0.colKind == 1) in0.colDef->resetProjectile(b != 0); else if (in0.colKind == 2) in0.colSticky->resetProjectile(b != 0); else if (in0.colKind == 3) in0.colRep->resetProjectile(b != 0); else if (in0.colKind == 4) in0.colRes->resetProjectile(b != 0); }
        else if (op == "stick") { int hi; std::string h; in >> hi >> h; Mat4 t = Mat4::getIdentity(); int dummy=0; (void)dummy; if (hi < 0) { if (in0.colKind == 1) in0.colDef->stickAbsolute(t); else if (in0.colKind == 2) in0.colSticky->stickAbsolute(t); else if (in0.colKind == 3) in0.colRep->stickAbsolute(t); else if (in0.colKind == 4) in0.colRes->stickAbsolute(t); } else { IObject* host = targetAt(hi); if (in0.colKind == 1) in0.colDef->stick(host, t); else if (in0.colKind == 2) in0.colSticky->stick(host, t); else if (in0.colKind == 3) in0.colRep->stick(host, t); else if (in0.colKind == 4) in0.colRes->stick(host, t); } }
        else if (op == "det_update") { std::string d; in >> d; float dt = num(d.c_str()); if (in0.detKind == 1) in0.detDef->updateComponent(dt, 0); else if (in0.detKind == 2) static_cast<DefaultDetonationComp*>(in0.detRep)->updateComponent(dt, 0); }
        else if (op == "det_activate") { if (in0.detKind == 1) in0.detDef->activate(); else if (in0.detKind == 2) in0.detRep->activate(); }
        else if (op == "det_target") { int ti; in >> ti; IObject* t = targetAt(ti); if (in0.detKind == 1) in0.detDef->setTargetObject(t); else if (in0.detKind == 2) static_cast<DefaultDetonationComp*>(in0.detRep)->setTargetObject(t); }
        else if (op == "det_done") { bool r = false; if (in0.detKind == 1) r = in0.detDef->getDetonate(); else if (in0.detKind == 2) r = static_cast<DefaultDetonationComp*>(in0.detRep)->getDetonate(); SAY("%d", r ? 1 : 0); }
        else if (op == "det_set_done") { int b; in >> b; if (in0.detKind == 1) in0.detDef->setDetonate(b != 0); else if (in0.detKind == 2) static_cast<DefaultDetonationComp*>(in0.detRep)->setDetonate(b != 0); }
        else if (op == "det_time") { float r = 0; if (in0.detKind == 1) r = in0.detDef->getTimeUntilCanDetonate(); else if (in0.detKind == 2) r = static_cast<DefaultDetonationComp*>(in0.detRep)->getTimeUntilCanDetonate(); SAY("%u", bits(r)); }
        else if (op == "fol_update") { std::string d; in >> d; float dt = num(d.c_str()); if (in0.folKind == 1) in0.folDef->updateComponent(dt, 0); else if (in0.folKind == 2) in0.folPre->updateComponent(dt, 0); }
        else if (op == "fol_activate") { if (in0.folKind == 1) in0.folDef->activate(); else if (in0.folKind == 2) in0.folPre->activate(); }
        else if (op == "fol_from") { unsigned t; in >> t; if (in0.folKind == 1) in0.folDef->setDelayTick(t); else if (in0.folKind == 2) in0.folPre->setDelayTick(t); }
        else if (op == "fol_target") { int ti; in >> ti; IObject* t = targetAt(ti); if (in0.folKind == 1) in0.folDef->setTargetObject(t); else if (in0.folKind == 2) in0.folPre->setTargetObject(t); }
        else if (op == "seek_update") { std::string d; in >> d; float dt = num(d.c_str()); if (in0.seekKind == 1) in0.seekFix->updateComponent(dt, 0); else if (in0.seekKind == 2) in0.seekClo->updateComponent(dt, 0); }
        else if (op == "seek_activate") { if (in0.seekKind == 1) in0.seekFix->activate(); else if (in0.seekKind == 2) in0.seekClo->activate(); }
        else if (op == "seek_target") { int ti, forced = 0; in >> ti; in >> forced; IObject* t = targetAt(ti); if (in0.seekKind == 1) in0.seekFix->setTargetObject(t, forced != 0); else if (in0.seekKind == 2) in0.seekClo->setTargetObject(t, forced != 0); }
        else if (op == "seek_got") { int r = -2; if (in0.seekKind == 1) r = indexOf(in0.seekFix->getTargetObject()); else if (in0.seekKind == 2) r = indexOf(in0.seekClo->getTargetObject()); SAY("%d", r); }
        else if (op == "rico") { std::string a,b,c,d,e,f,g,h,k,kept; in >> a>>b>>c>>d>>e>>f>>g>>h>>k>>kept; bool r = in0.p->ricochet(Vec3{num(a.c_str()),num(b.c_str()),num(c.c_str())}, Vec3{num(d.c_str()),num(e.c_str()),num(f.c_str())}, Vec3{num(g.c_str()),num(h.c_str()),num(k.c_str())}, num(kept.c_str())); SAY("%d", r ? 1 : 0); }
        else if (op == "pierce") { int ti; std::string a,b,c,own,mat,kept; in >> ti >> a>>b>>c>>own>>mat>>kept; bool r = in0.p->penetrate(targetAt(ti), Vec3{num(a.c_str()),num(b.c_str()),num(c.c_str())}, snum(own.c_str()), snum(mat.c_str()), num(kept.c_str())); SAY("%d", r ? 1 : 0); }
        else if (op == "ricoraw") { std::string a,b,c,d,e,f,g,h,k,kept,full,life; in >> a>>b>>c>>d>>e>>f>>g>>h>>k>>kept>>full>>life; float last = in0.p->m_exactLaunchTime; Vec3 start = in0.p->m_startPos; float dmg = in0.p->m_damage; bool r = in0.ric->ricochet(Vec3{num(a.c_str()),num(b.c_str()),num(c.c_str())}, Vec3{num(d.c_str()),num(e.c_str()),num(f.c_str())}, Vec3{num(g.c_str()),num(h.c_str()),num(k.c_str())}, num(kept.c_str()), num(full.c_str()), num(life.c_str()), last, start, dmg); in0.p->m_exactLaunchTime=last; in0.p->m_startPos=start; in0.p->m_damage=dmg; SAY("%d", r ? 1 : 0); }
        else if (op == "pierceraw") { int ti; std::string a,b,c,own,mat,kept,minD,life; in >> ti >> a>>b>>c>>own>>mat>>kept>>minD>>life; float outTime = in0.p->m_exactLaunchTime; Vec3 outPos = in0.p->m_startPos; float outDmg = in0.p->m_damage; bool r = in0.pen->penetrate(targetAt(ti), Vec3{num(a.c_str()),num(b.c_str()),num(c.c_str())}, snum(own.c_str()), snum(mat.c_str()), num(kept.c_str()), num(minD.c_str()), num(life.c_str()), outTime, outPos, outDmg); in0.p->m_exactLaunchTime=outTime; in0.p->m_startPos=outPos; in0.p->m_damage=outDmg; SAY("%d", r ? 1 : 0); }
        else { std::fprintf(stderr, "what is %s\n", op.c_str()); return 2; }
        show(op.c_str(), out);
    }
    return 0;
}
