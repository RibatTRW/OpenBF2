// Plays a script of calls on the game's own ArmorGLComp and ArmorGLCompTemplate and prints every field after
// each call. checks/programs/check_damage plays the same script in Blood and must print the same.
//
// Usage: damage <script>
//
// The object world is a stand-in: templates and objects keep what the armour reads, and the globals it asks
// (game logic, the object manager, the heightmap, the template manager) are tables that record or answer.
#include <cctype>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "Core/Ids.h"
#include "Core/System.h"
#include "Game/IGame.h"
#include "Game/IGameLogic.h"
#include "Game/Objects/Base/SimpleObjectTemplate.h"
#include "Game/Objects/GameLogicComp/ArmorGLComp.h"
#include "Game/Objects/GameLogicComp/ArmorGLCompTemplate.h"
#include "Game/Objects/GameLogicComp/DamageEffects.h"
#include "Game/Objects/GameLogicComp/IArmorGLComp.h"
#include "Game/Objects/IObjectTemplate.h"
#include "Game/Objects/Object.h"
#include "Physics/HeightmapCluster.h"
#include "Physics/ResponsePhysicsManager.h"
#include "Physics/PhysicsNodeManager.h"
#include "Scene/Object/ObjectManager.h"
#include "Scene/Object/ObjectTypes/Base/ObjectTemplateManager.h"
#include "Scene/Object/PlayerManager.h"

using namespace dice::hfe;
using namespace dice::hfe::world;
using std::string;
using std::vector;

namespace dice {
namespace hfe {
bool isDedicated() { return false; }
namespace world {
extern IBase* heightmapCluster;
extern ResponsePhysicsManager* responsePhysicsManager;
extern PhysicsNodeManager* physicsNodeManager;
void wakeUpObjects(const Vec3&, float, const IObject*, bool) {}
}
}
}

// Printing helpers.

static string text(const char* format, ...)
{
    char buffer[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof buffer, format, args);
    va_end(args);
    return buffer;
}
static uint32_t bits(float f) { uint32_t n; memcpy(&n, &f, 4); return n; }
static float from_text(const string& s) { return strtof(s.c_str(), 0); }
static Vec3 vec_from_text(const string& s)
{
    Vec3 v = { 0.0f, 0.0f, 0.0f };
    float* out[3] = { &v.x, &v.y, &v.z };
    const char* p = s.c_str();
    for (int i = 0; i < 3; ++i)
    {
        char* end = 0;
        *out[i] = strtof(p, &end);
        while (*end && *end != '/' && *end != ',' && *end != ' ') ++end;
        if (*end) ++end;
        p = end;
    }
    return v;
}
static string show(const Vec3& v) { return text("%u,%u,%u", bits(v.x), bits(v.y), bits(v.z)); }

static vector<string> stopped, played, started, output;
static size_t seen_stopped, seen_played, seen_started;
static void flush_events()
{
    while (seen_stopped < stopped.size()) output.push_back(stopped[seen_stopped++]);
    while (seen_played < played.size()) output.push_back(played[seen_played++]);
    while (seen_started < started.size()) output.push_back(started[seen_started++]);
}

// Stand-ins.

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
    void* slots[1024];
    Table() { for (void*& s : slots) s = reinterpret_cast<void*>(&nothing); }
    template <class M, class F> Table& on(M method, F* function)
    {
        slots[slot(method)] = reinterpret_cast<void*>(function);
        return *this;
    }
};
struct StandIn { void** table; };
static Table* table_of(StandIn* s) { return reinterpret_cast<Table*>(s->table); }
template <class T> static T* as(StandIn* s) { return reinterpret_cast<T*>(s); }

static std::map<string, IObjectTemplate*> effects;  // lower-cased name -> effect template
static string lower(string s) { for (char& c : s) c = char(std::tolower((unsigned char)c)); return s; }

static float ground_height = 0.0f;
static float owner_radius = 0.0f;
static Object* current_owner = 0;
static std::map<IObject*, uint64_t> real_ids;
static uint64_t next_object_id = 1;

struct TestObject;

struct EffectTemplate : public SimpleObjectTemplate
{
    string label;
    unsigned int cls;
    EffectTemplate(const string& n, unsigned int c) : label(n), cls(c) {}
    unsigned int getClassID() const override { return cls; }
    const string& getName() const override { return label; }
    IObject* createObject() const override;
    void preCache() const override {}
};

struct TestObject : public Object
{
    TestObject(const IObjectTemplate* t) : Object(t) {}
    float getPhysicBoundingRadius() const override { return owner_radius; }
    void init() override {}
    void handleMessage(TemplateMessage message, world::IPlayer* player, bool flag) override
    {
        if (message == static_cast<TemplateMessage>(24) || message == static_cast<TemplateMessage>(25))
        {
            started.push_back(text("say message| %d||", int(message)));
            return;
        }
        if (message == static_cast<TemplateMessage>(0))
        {
            const bool attached = getParent() != 0;
            const Vec3 origin = attached ? current_owner->getAbsolutePosition()
                                         : Vec3{ getAbsoluteTransformation().m[12],
                                                 getAbsoluteTransformation().m[13],
                                                 getAbsoluteTransformation().m[14] };
            played.push_back("play " + getTemplate()->getName() + (attached ? " 1 " : " 0 ") + show(origin));
        }
    }
    void destroy(bool force) override
    {
        if (!force) return;
        stopped.push_back(text("stop %lu", (unsigned long)(real_ids.count(this) ? real_ids[this] : 0)));
        if (IObject* p = getParent()) p->removeChild(this);
    }
};

IObject* EffectTemplate::createObject() const
{
    TestObject* o = new TestObject(this);
    o->m_relativeTransformation = new Mat4(Mat4::getIdentity());
    o->m_objectId = unsigned(next_object_id);
    real_ids[o] = next_object_id;
    ++next_object_id;
    return o;
}

struct OwnerTemplate : public SimpleObjectTemplate
{
    unsigned int cls;
    explicit OwnerTemplate(unsigned int c) : cls(c) {}
    unsigned int getClassID() const override { return cls; }
};

// The fake globals and their answer tables.

static EffectTemplate* find_effect(const string& name)
{
    std::map<string, IObjectTemplate*>::iterator it = effects.find(lower(name));
    return it == effects.end() ? 0 : static_cast<EffectTemplate*>(it->second);
}

static Table& template_manager_table()
{
    static Table t;
    t.on(static_cast<IObjectTemplate* (ObjectTemplateManager::*)(const string&) const>(&ObjectTemplateManager::getTemplate),
         +[](StandIn*, const string& name) -> IObjectTemplate* { return find_effect(name); });
    return t;
}

static Table& game_table()
{
    static Table t;
    t.on(&IGame::destroyObject, +[](StandIn*, IObject* o) {
        const uint64_t id = real_ids.count(o) ? real_ids[o] : 0;
        started.push_back(text("say destroy_object| %lu||", (unsigned long)id));
        return true;
    });
    return t;
}

static Table& logic_table()
{
    static Table t;
    t.on(&IGameLogic::isServer, +[](StandIn*) { return false; })
        .on(&IGameLogic::getGameStatus, +[](StandIn*) { return 1; })
        .on(&IGameLogic::isPrecaching, +[](StandIn*) { return false; })
        .on(&IGameLogic::handleExplosion, +[](StandIn*, Vec3 pos, float radius, int material, float damage,
            world::IPlayer* lastHit, IArmorGLComp*, int, IObject*, IObject*, float force, IObject*, IObject*, float, bool, bool) {
            started.push_back(text("say explosion| %d| %u %u %u %u %u %u|%s", material, bits(radius), bits(pos.x),
                                   bits(pos.y), bits(pos.z), bits(damage), bits(force), lastHit ? "p" : ""));
        })
        .on(&IGameLogic::doImpact, +[](StandIn*, int material, int, MaterialCollisionType, const Vec3& at,
            const Vec3&, const Vec3&, IObject*, IObject*, IProjectileObject*, CollisionFaceInfo*, Vec3, bool) {
            started.push_back(text("say impact| %d| %u %u %u|", material, bits(at.x), bits(at.y), bits(at.z)));
        })
        .on(&IGameLogic::giveDamage, +[](StandIn*, IObject*, float amount, world::IPlayer*, std::list<WeakPtr<world::IPlayer> >*,
            IObject*, int, IObject*, IObject*, Vec3, Vec3, int, bool, bool, bool) {
            started.push_back(text("say give_damage| | %u|", bits(amount)));
            return false;
        })
        .on(&IGameLogic::getStrategicObjectMap, +[](StandIn*) -> std::map<string, StrategicObjectHolder*>* {
            return 0;
        });
    return t;
}

static Table& player_manager_table()
{
    static Table t;
    t.on(&PlayerManager::getLocalHumanPlayer, +[](StandIn*) -> world::IPlayer* { return 0; });
    return t;
}

static Table& heightmap_table()
{
    static Table t;
    t.on(&IHeightmapCluster::getHeightAndNormalInWorldCoords,
         +[](StandIn*, float, float, Vec3& normal, unsigned char& material) -> TerrainContactHeight {
            normal = Vec3{ 0.0f, 0.0f, 0.0f };
            material = 0;
            return TerrainContactHeight(ground_height);
        });
    return t;
}

static Table& manager_table()
{
    static Table t;
    return t;
}

static Table& response_manager_table()
{
    static Table t;
    t.on(&ResponsePhysicsManager::addObject, +[](StandIn*, IObject*) {})
        .on(&ResponsePhysicsManager::removeObject, +[](StandIn*, IObject*) {});
    return t;
}

// The script.

static ArmorGLCompTemplate* armor_template = 0;
static ArmorGLComp* armor = 0;
static unsigned int owner_class = 77;
static bool have_owner = false;

static string show_state()
{
    ArmorGLComp& a = *armor;
    string out = text("A %d %u %u %d %d %d %d%d%d%d %u %u %u %d %d %d %d %u %s %s %u %d %d %u %d %d %d",
        a.m_status, bits(a.m_hitPoints), bits(a.m_previousHitPoints), int(a.m_destroyed),
        int(a.m_criticallyDamaged), int(a.m_sendingMessage), int(a.m_byte57), int(a.m_byte58),
        int(a.m_byte59), int(a.m_byte5A), bits(a.m_wreckTime), bits(a.m_destroyedTime),
        bits(a.m_lastCollisionHeight), a.m_lastHitMaterialIndex, a.m_lastGroundHitMaterialIndex,
        a.m_lastHitBoneIndex, int(a.m_lastHitCanTK), bits(a.m_lastHitTimeout),
        show(a.m_lastHitDirection).c_str(), show(a.m_lastHitPlace).c_str(), a.m_invulnerableUntilTick,
        int(a.m_byte188), int(a.m_byte238), bits(a.m_accumulatedDamageNorm), int(a.m_effects == 0),
        a.m_colHead, a.m_colTail);
    for (int k = a.m_colHead; k != a.m_colTail; k = (k + 1) & 0xF)
    {
        const uint64_t id = (a.m_colObjects[k] && real_ids.count(a.m_colObjects[k]))
                                ? real_ids[a.m_colObjects[k]]
                                : (uint64_t)(uintptr_t)a.m_colObjects[k];
        out += text(" %lu:%u", (unsigned long)id, bits(a.m_colValues[k]));
    }
    out += text(" | %d", a.m_effectCount);
    for (int e = 0; e < a.m_effectCount; ++e) out += text(" %u", a.m_effectIds[e]);
    const char* last = "-";
    string lastkey;
    if (a.m_lastDamageEffects && armor_template)
    {
        for (std::map<int, DamageEffects*>::iterator it = armor_template->m_damageEffects.begin();
             it != armor_template->m_damageEffects.end(); ++it)
            if (it->second == a.m_lastDamageEffects) lastkey = text("%d", it->first);
        if (!lastkey.empty()) last = lastkey.c_str();
    }
    out += " | ";
    out += last;
    out += text(" | %lu", (unsigned long)a.m_handledCollisions.size());
    for (std::map<int, std::vector<ArmorGLComp::HandledCollision*>*>::iterator it = a.m_handledCollisions.begin();
         it != a.m_handledCollisions.end(); ++it)
    {
        out += text(" %d:%lu", it->first, (unsigned long)it->second->size());
        for (size_t k = 0; k < it->second->size(); ++k)
        {
            ArmorGLComp::HandledCollision* h = (*it->second)[k];
            const uint64_t id = (h->object && real_ids.count(h->object))
                                    ? real_ids[h->object]
                                    : (uint64_t)(uintptr_t)h->object;
            out += text(" %d:%lu:%u", h->first, (unsigned long)id, bits(h->timer));
        }
    }
    return out;
}

static IObject* other_object(const string& s)
{
    return reinterpret_cast<IObject*>((uintptr_t)strtoull(s.c_str(), 0, 10));
}

static void apply_property(vector<string>& f)
{
    // f: set <property> <words...>
    const string prop = f[1];
    const size_t base = 2;
    const size_t n = f.size() - base;
#define W(i) (base + (i) < f.size() ? f[base + (i)] : string())
#define F(i) from_text(W(i))
#define I(i) atoi(W(i).c_str())
#define B(i) (W(i) == "1")
    ArmorGLCompTemplate* t = armor_template;
    bool known = true;
    if (prop == "armor.wreckhitpoints") t->setWreckHitPoints(F(0));
    else if (prop == "armor.hitpoints") t->setHitPoints(F(0));
    else if (prop == "armor.maxhitpoints") t->setMaxHitPoints(F(0));
    else if (prop == "armor.attackdamage") t->setAttackDamage(F(0));
    else if (prop == "armor.anglemod") t->setAngleMod(F(0));
    else if (prop == "armor.speedmod") t->setSpeedMod(F(0));
    else if (prop == "armor.defaultmaterial") t->setDefaultMaterial(I(0));
    else if (prop == "armor.explosionradius") t->setExplosionRadius(F(0));
    else if (prop == "armor.explosiondamage") t->setExplosionDamage(F(0));
    else if (prop == "armor.explosionmaterial") t->setExplosionMaterial(I(0));
    else if (prop == "armor.explosionforce") t->setExplosionForce(F(0));
    else if (prop == "armor.explosionforcemod") t->setExplosionForceMod(F(0));
    else if (prop == "armor.explosionforcemax") t->setExplosionForceMax(F(0));
    else if (prop == "armor.wreckexplosionradius") t->setWreckExplosionRadius(F(0));
    else if (prop == "armor.wreckexplosiondamage") t->setWreckExplosionDamage(F(0));
    else if (prop == "armor.wreckexplosionmaterial") t->setWreckExplosionMaterial(I(0));
    else if (prop == "armor.wreckexplosionforce") t->setWreckExplosionForce(F(0));
    else if (prop == "armor.wreckexplosionforcemod") t->setWreckExplosionForceMod(F(0));
    else if (prop == "armor.wreckexplosionforcemax") t->setWreckExplosionForceMax(F(0));
    else if (prop == "armor.hplostwhilecriticaldamage") t->setHpLostWhileCriticalDamage(F(0));
    else if (prop == "armor.hplostwhileupsidedown") t->setHpLostWhileUpSideDown(F(0));
    else if (prop == "armor.hplostwhileinwater") t->setHpLostWhileInWater(F(0));
    else if (prop == "armor.hplostwhileindeepwater") t->setHpLostWhileInDeepWater(F(0));
    else if (prop == "armor.waterdamagedelay") t->setWaterDamageDelay(F(0));
    else if (prop == "armor.deepwaterdamagedelay") t->setDeepWaterDamageDelay(F(0));
    else if (prop == "armor.waterlevel") t->setWaterLevel(F(0));
    else if (prop == "armor.deepwaterlevel") t->setDeepWaterLevel(F(0));
    else if (prop == "armor.canberepairedwhenwreck") t->setCanBeRepairedWhenWreck(B(0));
    else if (prop == "armor.criticaldamage") t->setCriticalDamage(F(0));
    else if (prop == "armor.timetostayaswreck") t->setTimeToStayAsWreck(F(0));
    else if (prop == "armor.timetostayafterdestroyed") t->setTimeToStayAfterDestroyed(F(0));
    else if (prop == "armor.alignlasteffecttohitdirection") t->setAlignLastEffectToHitDirection(B(0));
    else if (prop == "armor.wreckdelay") t->setWreckDelay(F(0));
    else if (prop == "armor.hidechildrenonspectaculardeath") t->setHideChildrenOnSpectacularDeath(B(0));
    else if (prop == "armor.destroyonspectaculardeath") t->setDestroyOnSpectacularDeath(B(0));
    else if (prop == "armor.canbedestroyed") t->setCanBeDestroyed(B(0));
    else if (prop == "armor.showdamageasdirt") t->setShowDamageAsDirt(F(0));
    else if (prop == "armor.usemmondeath") t->setUseMMOnDeath(B(0));
    else if (prop == "armor.addarmoreffect" || prop == "armor.addarmoreffectspectacular")
    {
        const Vec3 pos = vec_from_text(W(2));
        const Vec3 dir = vec_from_text(W(3));
        if (prop == "armor.addarmoreffect")
            t->addArmorEffect(I(0), W(1), pos, dir);
        else
            t->addArmorEffectSpectacular(I(0), W(1), pos, dir);
    }
    else if (prop == "armor.addwreckarmoreffect")
        t->addWreckArmorEffect(I(0), W(1), vec_from_text(W(2)), vec_from_text(W(3)));
    else known = false;
    if (!known) output.push_back("R 0");
#undef W
#undef F
#undef I
#undef B
}

int main(int, char** argv)
{
    // The object world's lists are not part of this check: every call to them answers nothing or records one item.
    static StandIn manager_obj; manager_obj.table = manager_table().slots;
    static StandIn template_manager_obj; template_manager_obj.table = template_manager_table().slots;
    static StandIn game_obj; game_obj.table = game_table().slots;
    static StandIn logic_obj; logic_obj.table = logic_table().slots;
    static StandIn player_manager_obj; player_manager_obj.table = player_manager_table().slots;
    static StandIn heightmap_obj; heightmap_obj.table = heightmap_table().slots;
    static StandIn response_obj; response_obj.table = response_manager_table().slots;
    Object::mObjectManager = as<ObjectManager>(&manager_obj);
    objectManager = as<ObjectManager>(&manager_obj);
    objectTemplateManager = as<ObjectTemplateManager>(&template_manager_obj);
    dice::hfe::game = as<IGame>(&game_obj);
    gameLogic = as<IGameLogic>(&logic_obj);
    playerManager = as<PlayerManager>(&player_manager_obj);
    heightmapCluster = reinterpret_cast<IBase*>(&heightmap_obj);
    responsePhysicsManager = as<ResponsePhysicsManager>(&response_obj);

    std::ifstream script(argv[1]);
    string line;
    while (std::getline(script, line))
    {
        if (line.empty()) continue;
        std::istringstream in(line);
        vector<string> f;
        string word;
        while (in >> word) f.push_back(word);
        const string op = f[0];
        if (op == "new")
        {
            armor = 0;
            armor_template = 0;
            current_owner = 0;
            have_owner = false;
            real_ids.clear();
            next_object_id = 1;
            ground_height = 0.0f;
            owner_radius = 0.0f;
            effects.clear();
            stopped.clear(); played.clear(); started.clear();
            seen_stopped = seen_played = seen_started = 0;
            WorldPref::resetTickCount(0);
            WorldPref::resetWorldTime(0.0);
            continue;
        }
        if (op == "fx")
        {
            EffectTemplate* t = new EffectTemplate(f[1], 77);
            effects[lower(f[1])] = t;
            continue;
        }
        if (op == "tpl")
        {
            armor_template = new ArmorGLCompTemplate();
            owner_class = f.size() > 2 && f[2] == "1" ? CID_SoldierTemplate : 77;
            continue;
        }
        if (op == "set")
        {
            apply_property(f);
            continue;
        }
        if (op == "add")
        {
            const unsigned int cls = owner_class;
            OwnerTemplate* kind = new OwnerTemplate(cls);
            TestObject* owner = new TestObject(kind);
            owner->m_objectId = 1;
            real_ids[owner] = 1;
            current_owner = owner;
            if (cls == CID_SoldierTemplate)
            {
                // A soldier with no parent asks its ragdoll; a parent skips that and keeps only the seat and
                // max-wreck-time gates, which is what the Blood side models.
                TestObject* parent = new TestObject(new OwnerTemplate(77));
                parent->m_child = owner;
                owner->m_parent = parent;
                owner->m_relativeTransformation = new Mat4(Mat4::getIdentity());
            }
            armor = static_cast<ArmorGLComp*>(armor_template->createComponent());
            armor->init(owner);
            have_owner = true;
            continue;
        }
        if (!have_owner && op != "where" && op != "ground") continue;
        string said;
        if (op == "where")
        {
            Mat4 t = Mat4::getIdentity();
            t.m[12] = from_text(f[1]); t.m[13] = from_text(f[2]); t.m[14] = from_text(f[3]);
            if (current_owner)
            {
                // Keep both stored transforms in step; the parented test owner never marks the cached
                // absolute transform dirty, so reading it back would otherwise stay at the identity.
                current_owner->m_absoluteTransformation = t;
                if (current_owner->m_parent) *current_owner->m_relativeTransformation = t;
            }
        }
        else if (op == "ground") { ground_height = from_text(f[1]); owner_radius = from_text(f[2]); }
        else if (op == "tick") WorldPref::resetTickCount(unsigned(atoi(f[1].c_str())));
        else if (op == "time") WorldPref::resetWorldTime(double(from_text(f[1])));
        else if (op == "hp") armor->setHitPoints(from_text(f[1]));
        else if (op == "inner") armor->_setHitPoints(from_text(f[1]));
        else if (op == "update") armor->handleUpdate(from_text(f[1]));
        else if (op == "play") armor->playEffect();
        else if (op == "destroy") armor->destroy();
        else if (op == "full") armor->fullDestroy();
        else if (op == "reset") armor->reset();
        else if (op == "revive") armor->setSoldierIsRevived();
        else if (op == "spec") armor->m_byte238 = f.size() > 1 && f[1] == "1";
        else if (op == "mat") armor->setLastHitMaterialIndex(atoi(f[1].c_str()));
        else if (op == "bone") armor->setLastHitBoneIndex(atoi(f[1].c_str()), f.size() > 2 && f[2] == "1");
        else if (op == "dir") { Vec3 v = { from_text(f[1]), from_text(f[2]), from_text(f[3]) };
            armor->setLastHitDirection(v, f.size() > 4 && f[4] == "1"); }
        else if (op == "place") { Vec3 v = { from_text(f[1]), from_text(f[2]), from_text(f[3]) }; armor->setLastHitPlace(v); }
        else if (op == "cantk") armor->setLastHitCanTK(f[1] == "1");
        else if (op == "dmgtype") armor->setLastDamageType(atoi(f[1].c_str()));
        else if (op == "colheight") armor->setLastCollisionHeight(from_text(f[1]));
        else if (op == "accum") armor->accumulateDamageNorm(from_text(f[1]));
        else if (op == "hitnone") armor->setLastHitPlayer(0);
        else if (op == "clearfx") armor->ClearEffects();
        else if (op == "coll") said = armor->collision(atoi(f[1].c_str()), atoi(f[2].c_str()), other_object(f[3])) ? "1" : "0";
        else if (op == "addcol") armor->addColObject(other_object(f[1]));
        else if (op == "clearcollist") armor->clearColObjectList();
        else if (op == "incol") said = armor->isInColList(other_object(f[1])) ? "1" : "0";
        else if (op == "invuln") said = armor->isInvunerable() ? "1" : "0";
        else if (op == "collflag") said = armor->collision() ? "1" : "0";
        else if (op == "crit") said = armor->isCriticalDamaged() ? "1" : "0";
        else if (op == "status") said = text("%d", armor->getStatus());
        else if (op == "force") said = text("%u %u", bits(armor->getExplosionForceMax()), bits(armor->getExplosionForceMod()));
        else output.push_back("what " + op);
        if (!said.empty()) output.push_back("R " + said);
        flush_events();
        if (have_owner)
        {
            // The Blood side prints status_of, the live status; the cached field agrees after every update.
            output.push_back(show_state());
        }
    }
    for (size_t i = 0; i < output.size(); ++i) std::printf("%s\n", output[i].c_str());
    return 0;
}
