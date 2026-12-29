// Plays a script of steps against the game's own ObjectManager, Object, SimpleObject, Bundle, EventManager,
// NetworkManager and PlayerManager, and prints what they called and every field after every step.
// checks/programs/check_objects plays the same script in Blood and must print the same.
//
// Usage: objects <pool|no-pool> <script>
//
// The classes around them (physics nodes, responses, meshes, spatial lists, armour, seats, the camera) are stand-ins
// that write down each call. A stand-in is a table of functions that do nothing but for the slots set below, so that
// it needs no body for the hundred methods nobody calls here.
#include <cstdarg>
#include <csignal>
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

#include "Core/ClassManager.h"
#include "Core/EventManager.h"
#include "Core/Ids.h"
#include "Core/SettingsRepostitory.h"
#include "Core/System.h"
#include "Game/GameLogic/Player.h"
#include "Game/IGameLogic.h"
#include "Game/SingletonServer.h"
#include "Game/Objects/Base/Bundle.h"
#include "Game/Objects/Base/BundleTemplate.h"
#include "Game/Objects/Base/SimpleObject.h"
#include "Game/Objects/Game/PlayerControlObject.h"
#include "Game/Objects/GameLogicComp/IArmorGLComp.h"
#include "Game/Objects/IObjectTemplateComponent.h"
#include "Game/Objects/ISoldier.h"
#include "IO/Network/INetworkable.h"
#include "IO/Network/INetworkableObject.h"
#include "IO/Network/NetworkManager.h"
#include "IO/Network/NetworkableInfo.h"
#include "Physics/ICollisionMesh.h"
#include "Physics/IPhysicsNode.h"
#include "Physics/IResponsePhysics.h"
#include "Physics/LatencyCompensation.h"
#include "Physics/PhysicsNodeManager.h"
#include "Physics/ResponsePhysicsManager.h"
#include "RendMisc/IRenderView.h"
#include "RendMisc/IRenderer.h"
#include "Scene/Object/ICuller.h"
// Object.cpp itself, for the test of what a line can hit: it has no header.
#include "Scene/Object/Object.cpp"
#include "Scene/Object/ObjectCache.h"
#include "Scene/Object/ObjectManager.h"
#include "Scene/Object/ObjectPredicator.h"
#include "Scene/Object/ObjectTypes/Base/ObjectTemplateManager.h"
#include "Scene/Object/ObjectUtil.h"
#include "Scene/Object/PlayerManager.h"
#include "Scene/Object/PlayerScoreData.h"
#include "Game/Objects/CameraTemplate.h"
#include "Game/Objects/FreeCameraTemplate.h"
#include "Game/Objects/OverheadCameraTemplate.h"
#include "Game/Objects/Base/Camera.h"
#include "Game/Objects/Base/FreeCamera.h"
#include "Game/Objects/Game/OverheadCamera.h"
#include "Math/Quat.h"
#include "Animation/BoneAnimation/CameraSpring.h"
#include "Physics/HeightmapCluster.h"
#include "Physics/Heightmap.h"
#include "Game/GameServer/ServerInfo.h"
#include "Game/Objects/IPlayer.h"

using namespace dice::hfe;
using namespace dice::hfe::world;
using std::string;
using std::vector;

// Zeroed storage for global pointers the linked camera code only null-checks; the engine sources
// that define them are not part of this harness.
extern "C" {
void* ck_null_serverSettings asm("_ZN4dice3hfe14serverSettingsE") = 0;
void* ck_null_geometryTemplateManager asm("_ZN4dice3hfe25g_geometryTemplateManagerE") = 0;
void* ck_null_gBfSound asm("_ZN4dice3hfe9g_bfSoundE") = 0;
unsigned char ck_null_Rand[1024] asm("_ZN4dice3hfe4RandE");
}

namespace dice { namespace hfe {
extern ClassManager* classManager;
extern SettingsRepostitory* settings;
extern IGameLogic* gameLogic;
IBase* g_renderer;
INametagManager* SingletonServer::m_iNametagManager;
bool isDedicated() { return false; }
namespace world {
extern PhysicsNodeManager* physicsNodeManager;
extern ResponsePhysicsManager* responsePhysicsManager;
bool LatencyCompensation::m_isEnabled;
}
} }

// What is printed.

static vector<string> out;
static vector<string> steps;
static vector<string> drops(2);
static bool level_loaded;
static int line_number;
static string current_line;

static string text(const char* format, ...)
{
    char buffer[400];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof buffer, format, args);
    va_end(args);
    return buffer;
}
static void note(const char* what, uint64_t number) { out.push_back(what + std::to_string(number)); }
static void note(const string& what, uint64_t number) { note(what.c_str(), number); }
static uint32_t bits(float f) { uint32_t n; memcpy(&n, &f, 4); return n; }
static float from_bits(const string& s) { uint32_t n = strtoul(s.c_str(), 0, 10); float f; memcpy(&f, &n, 4); return f; }
static string show(const Vec3& v) { return text("%u,%u,%u", bits(v.x), bits(v.y), bits(v.z)); }
static string show(const Mat4& t)
{
    static const Mat4 plain = Mat4::getIdentity();
    if (!memcmp(t.m, plain.m, sizeof plain.m)) return "I";
    if (t.m[3] != 0 || t.m[7] != 0 || t.m[11] != 0 || t.m[15] != 1) return "broken";
    string s;
    for (int row = 0; row < 4; ++row)
        for (int col = 0; col < 3; ++col) s += text(s.empty() ? "%u" : ",%u", bits(t.m[row * 4 + col]));
    return s;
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
    void* slots[400];
    Table() { for (void*& s : slots) s = reinterpret_cast<void*>(&nothing); }
    template <class M, class F> Table& on(M method, F* function)
    {
        slots[slot(method)] = reinterpret_cast<void*>(function);
        return *this;
    }
};
struct StandIn
{
    void** table;
    uint64_t number;
    IObject* object;
    float radius;
};
static StandIn* stand_in(Table& table, uint64_t number = 0, IObject* object = 0, float radius = 0)
{
    return new StandIn{table.slots, number, object, radius};
}
template <class T> static T* as(StandIn* s) { return reinterpret_cast<T*>(s); }
template <unsigned Iid> static void* only(StandIn* s, unsigned iid) { return iid == Iid ? s : 0; }

static unsigned number_of(const IObject* object)
{
    if (object && objectManager)
        for (const auto& o : objectManager->m_allRegisteredObjects) if (o.second == object) return o.first;
    return 0;
}

static Table& node_table()
{
    static Table t;
    t.on(&IPhysicsNode::queryInterface, &only<IID_IPhysicsNode>)
        .on(&IPhysicsNode::setParent, +[](StandIn* s, StandIn* parent) {
            if (parent) note(text("node %lu on ", s->number), parent->number); else note("node free ", s->number);
        })
        .on(&IPhysicsNode::reset, +[](StandIn* s, bool) { note("node reset ", s->number); })
        .on(&IPhysicsNode::setEnabled, +[](StandIn* s, bool) { note("node on ", s->number); })
        .on(&IPhysicsNode::getIsMobile, +[](StandIn* s) { note("node mobile ", s->number); return true; })
        .on(&IPhysicsNode::setPositionalSpeed, +[](StandIn* s, const Vec3& v) { s->object = 0; out.push_back(text("node speed %u %u %u", bits(v.x), bits(v.y), bits(v.z))); })
        .on(&IPhysicsNode::setRotationalSpeed, +[](StandIn* s, const Vec3& v) { out.back() += text(" %u %lu", bits(v.x + v.y + v.z), s->number); });
    return t;
}
static Table& response_table()
{
    static Table t;
    t.on(&IResponsePhysics::queryInterface, &only<IID_IResponsePhysics>)
        .on(&IResponsePhysics::setDirtyNextToCheck, +[](StandIn* s) { note("near forget ", s->number); })
        .on(&IResponsePhysics::reset, +[](StandIn* s) { note("response reset ", s->number); })
        .on(&IResponsePhysics::setEnabled, +[](StandIn* s, bool) { note("response on ", s->number); })
        .on(&IResponsePhysics::updateEffect, +[](StandIn* s, float dt) { note(text("response effect %u ", bits(dt)), s->number); });
    return t;
}
static Table& mesh_table()
{
    static Table t;
    t.on(&ICollisionMesh::queryInterface, &only<IID_ICollisionMesh>)
        .on(&ICollisionMesh::reset, +[](StandIn* s) { note("mesh reset ", s->object->getObjectId()); })
        .on(&ICollisionMesh::getMaxBoundingRadius, +[](StandIn* s) { return s->radius; });
    return t;
}
static Table& armour_table()
{
    static Table t;
    t.on(&IArmorGLComp::queryInterface, &only<IID_IArmorGLComp>)
        .on(&IArmorGLComp::isSendingMessage, +[](StandIn* s) { note("armour tells ", s->number); return s->number % 2 == 1; });
    return t;
}
static world::IPlayer* ck_pco_occupant;
static Table& seats_table()
{
    static Table t;
    t.on(&IPlayerControlObject::queryInterface, +[](StandIn* s, unsigned iid) -> void* { return iid == IID_IObject ? s->object : 0; })
        .on(&IPlayerControlObject::getOccupingPlayer, +[](StandIn*) -> world::IPlayer* { return ck_pco_occupant; })
        .on(&IPlayerControlObject::removeChildVehicle, +[](StandIn* s, IObject* soldier) {
            note(text("passenger %u left ", soldier->getObjectId()), s->object->getObjectId());
        });
    return t;
}
static Table& soldier_table() { static Table t; return t; }

static Table& node_manager_table()
{
    static Table t;
    t.on(&PhysicsNodeManager::addPhysicsNode, +[](void*, StandIn* node) { note("node add ", node->number); })
        .on(&PhysicsNodeManager::removePhysicsNode, +[](void*, StandIn* node) { note("node remove ", node->number); });
    return t;
}
static Table& response_manager_table()
{
    static Table t;
    t.on(&ResponsePhysicsManager::addObject, +[](void*, IObject* o) { note("body add ", o->getObjectId()); })
        .on(&ResponsePhysicsManager::removeObject, +[](void*, IObject* o) { note("body remove ", o->getObjectId()); });
    return t;
}

// The spatial lists: ObjectManager makes them in the order still, moving, still untouched, moving untouched, latency.
struct Spot : CullerObject
{
    int list; Vec3 place; float radius;
    Spot(ICuller* c, int list, const Vec3& place, float radius) : CullerObject(c), list(list), place(place), radius(radius) {}
};
static int spots[5], lists_made;
static StandIn* new_list()
{
    static Table t;
    t.on(&ICuller::createObject, +[](StandIn* s, const Vec3& place, float radius, IObject*) -> CullerObject* {
            ++spots[s->number];
            return new Spot(as<ICuller>(s), s->number, place, radius);
        })
        .on(&ICuller::getNumberOfObjects, +[](StandIn* s) { return spots[s->number]; })
        .on(&ICuller::destroyObject, +[](StandIn* s, CullerObject* spot) { --spots[s->number]; delete static_cast<Spot*>(spot); })
        .on(static_cast<CullerObject* (ICuller::*)(CullerObject*, const Vec3&, float)>(&ICuller::updateObject),
            +[](StandIn*, CullerObject* spot, const Vec3& place, float radius) -> CullerObject* {
                static_cast<Spot*>(spot)->place = place;
                static_cast<Spot*>(spot)->radius = radius;
                return spot;
            });
    return stand_in(t, lists_made++);
}

static Mat4 camera = Mat4::getIdentity();
static float far_plane = 1, field_of_view = 1;

// Test components.

static void run(const string& step, const char* inside);

static void called(const char* kind, const string& what, uint64_t number)
{
    note(what, number);
    if (steps.empty()) return;
    const string step = steps.front();
    steps.erase(steps.begin());
    run(step, kind);
}

struct Part : IObjectComponent
{
    unsigned id; bool updates; IObject* object; int refs;
    Part(unsigned id, bool updates) : id(id), updates(updates), object(0), refs(1) {}
    void addRef() { ++refs; }
    int getRef() { return refs; }
    int release() { return --refs; }
    void* queryInterface(unsigned iid) const { return iid == IID_IObjectComponent || iid == id ? const_cast<Part*>(this) : 0; }
    unsigned getInterfaceID() const { return id; }
    void init(IObject* o) { called("init", text("init %u ", id), o->getObjectId()); }
    void destroy() { called("destroy", text("destroy %u ", id), object->getObjectId()); }
    void setObject(IObject* o) { object = o; }
    IObject* getObject() const { return object; }
    bool hasUpdate() const { return updates; }
    void handleUpdate(float dt) { called("update", text("update %u %u ", id, bits(dt)), object->getObjectId()); }
    void handleMessage(TemplateMessage m, world::IPlayer*, bool) { called("message", text("message %u %d ", id, int(m)), object->getObjectId()); }
};
struct PartTemplate : IObjectTemplateComponent
{
    unsigned id; bool updates; int refs;
    PartTemplate(unsigned id, bool updates) : id(id), updates(updates), refs(1) {}
    void addRef() { ++refs; }
    int getRef() { return refs; }
    int release() { return --refs; }
    void* queryInterface(unsigned iid) const { return iid == IID_IObjectTemplateComponent ? const_cast<PartTemplate*>(this) : 0; }
    unsigned getClassID() const { return id; }
    unsigned getInterfaceID() { return id; }
    IObjectComponent* createComponent() { return new Part(id, updates); }
    void objectCreated(IObject* o) { note(text("made with %u ", id), o->getObjectId()); }
    void objectDestroyed(IObject* o) { note(text("gone with %u ", id), o->getObjectId()); }
    void setTemplate(IObjectTemplate*) {}
    void* queryImplementation(unsigned) { return 0; }
};

struct NetObject : io::INetworkableObject
{
    void addRef() {}
    int getRef() { return 1; }
    int release() { return 1; }
    void* queryInterface(unsigned) const { return const_cast<NetObject*>(this); }
    void predict(float) {}
};
struct Net : io::INetworkable
{
    explicit Net(IObject* object)
    {
        static Table info;
        NetObject* o = new NetObject;
        o->m_object = object;
        o->m_ownerId = -1;
        m_networkableObject = o;
        m_networkableId = 0;
        m_basePriority = 0;
        m_networkableInfo = as<io::INetworkableInfo>(stand_in(info));
    }
    void addRef() {}
    int getRef() { return 1; }
    int release() { return 1; }
    void* queryInterface(unsigned iid) const
    {
        if (iid == io::IID_INetworkable) return const_cast<Net*>(this);
        return iid == io::IID_INetworkableObject ? m_networkableObject : 0;
    }
    bool init(void*) { return true; }
    void reset() { note("net reset ", m_networkableId); }
    unsigned getGhostStateMask() const { return 0; }
    void updateStateMask(unsigned*) {}
    bool getNetUpdate(io::BitStream&, io::BaseLineData*, unsigned, int) { return false; }
    void setNetUpdate(io::BitStream&, float, bool, io::BaseLineData*, int) {}
    bool getBaseLine(io::BaseLineData&) { return false; }
};

// Test classes: the game's own, with the class id the script asks for.

static const struct { const char* name; unsigned id; } classes[] = {
    {"Plain", CID_ObjectTemplate}, {"Simple", CID_SimpleObjectTemplate}, {"Bundle", CID_BundleTemplate},
    {"LightSource", CID_LightSourceTemplate}, {"Soldier", CID_SoldierTemplate},
    {"PlayerControlObject", CID_PlayerControlObjectTemplate}, {"Engine", CID_EngineTemplate},
    {"GenericFireArm", CID_GenericFireArmTemplate}, {"EffectBundle", CID_EffectBundleTemplate},
    {"AirDraftEffectBundle", CID_AirDraftEffectBundleTemplate}, {"WheelEffectBundle", CID_WheelEffectBundleTemplate},
    {"OverheadCamera", CID_OverheadCameraTemplate}, {"Zipline", CID_ZiplineTemplate},
    {"GrapplingHookRope", CID_GrapplingHookRopeTemplate}};
static unsigned class_id(const string& name)
{
    for (const auto& c : classes) if (name == c.name) return c.id;
    abort();
}

template <class Base> struct Tested : Base
{
    template <class T> explicit Tested(const T* t) : Base(t) {}
    // A deleted object keeps its memory, so that a pointer that is left over can be told from a new object.
    static void operator delete(void*) {}
    unsigned getClassID() const
    {
        const unsigned id = this->getTemplate()->getClassID();
        return id == CID_LightSourceTemplate ? CID_LightSource : id;
    }
    void* queryInterface(unsigned iid) const
    {
        const unsigned id = this->getTemplate()->getClassID();
        if (iid == IID_ISoldier) return id == CID_SoldierTemplate ? stand_in(soldier_table()) : 0;
        if (iid == IID_IPlayerControlObject)
            return stand_in(seats_table(), 0, const_cast<Tested*>(this));
        return Base::queryInterface(iid);
    }
};
struct Extra { unsigned id; bool node, response; float mesh; bool has_mesh; };

struct PlainTemplate : ObjectTemplate
{
    Extra extra;
    void addRef() {}
    int getRef() { return 1; }
    int release() { return 1; }
    void* queryInterface(unsigned) const { return 0; }
    unsigned getClassID() const { return extra.id; }
    IObject* createObject() const { return new Tested<Object>(this); }
};
template <class Base, class Made> struct TestedTemplate : Base
{
    Extra extra;
    void addRef() {}
    int release() { return 1; }
    unsigned getClassID() const { return extra.id; }
    IObject* createObject() const { return new Tested<Made>(this); }
    void setPhysicsNodeComponent(IObject* o) const
    {
        if (extra.node) o->setComponent(IID_IPhysicsNode, as<IBase>(stand_in(node_table(), 1000 + o->getObjectId())));
    }
    void setResponsePhysicsComponent(IObject* o) const
    {
        if (extra.response) o->setComponent(IID_IResponsePhysics, as<IBase>(stand_in(response_table(), 2000 + o->getObjectId())));
        if (extra.has_mesh) o->setComponent(IID_ICollisionMesh, as<IBase>(stand_in(mesh_table(), 0, o, extra.mesh)));
    }
    void addDriverDecals(IObject*) const {}
};

static vector<ObjectTemplate*> templates;
static IObjectTemplate* find_template(void*, const string& name)
{
    for (ObjectTemplate* t : templates) if (!strcasecmp(t->m_templateName.c_str(), name.c_str())) return t;
    return 0;
}

struct Listener : IEventListener
{
    uint64_t number;
    void handleEvent(EventCategory, unsigned id, EventNode*, void* data)
    {
        const intptr_t about = reinterpret_cast<intptr_t>(data);
        string what = "nothing 0";
        if (about & 1) what = text("number %d", int(about >> 1));
        else if (about) what = text("object %u", number_of(static_cast<IObject*>(data)));
        called("event", text("event %u %s to ", id, what.c_str()), number);
    }
};
static std::map<int, Listener*> listeners;
static io::NetworkManager* network;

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
static IObject* pick(const string& s)
{
    const auto& all = objectManager->m_allRegisteredObjects;
    if (all.empty()) return 0;
    auto it = all.begin();
    std::advance(it, number(s) % all.size());
    return it->second;
}
static unsigned flags_of(IObject* o) { return o->m_flags; }
static bool pooled(IObject* o) { return o->m_objectCacheId || flags_of(o) & 0x20; }
static bool pooled_below(IObject* o)
{
    if (pooled(o)) return true;
    for (IObject* c = o->m_child; c; c = c->m_sibling) if (pooled_below(c)) return true;
    return false;
}

static ObjectPredicator* predicator(const string& s)
{
    const Words w = split(s, ':');
    if (w[0] == "any") return new ObjectFlagPredicator(0);
    if (w[0] == "flags") return new ObjectFlagPredicator(flag_word(w[1]));
    if (w[0] == "flagsnot") return new ObjectFlagPredicatorEx(flag_word(w[1]), flag_word(w[2]));
    if (w[0] == "not") return new ObjectIgnorePredicator(flag_word(w[2]), pick(w[1]));
    if (w[0] == "family") return new RootObjectIgnorePredicator(flag_word(w[2]), pick(w[1]));
    if (w[0] == "is") return new ObjectInterfacePredicator(flag_word(w[2]), w[1] == "Soldier" ? IID_ISoldier : IID_IPlayerControlObject);
    if (w[0] == "isnot") return new ObjectIgnoreInterfacePredicator(flag_word(w[2]), w[1] == "Soldier" ? IID_ISoldier : IID_IPlayerControlObject);
    return new LineTestPredicator(0x100, w[1] == "-" ? 0 : getRootParent(pick(w[1])), w[2] == "1");
}
static void list(const vector<IObject*>& objects)
{
    string s = "= list";
    for (IObject* o : objects) s += text(" %u", number_of(o));
    out.push_back(s);
}

static void play_players(const Words& w);

// Playing one step. `inside` is the kind of call that took the step, or null at the top.
static void run(const string& step, const char* inside)
{
    const Words w = split(step, ' ');
    const string& op = w[0];
    out.push_back((inside ? "+ " : "> ") + step);
    const bool deep = inside && (!strcmp(inside, "update") || !strcmp(inside, "message"));
#define SKIP_IF(x) if (x) { out.push_back("skip"); return; }
    ObjectManager* const m = objectManager;

    if (op == "create")
    {
        SKIP_IF(templates.empty() || (inside && !deep) || m->m_allRegisteredObjects.size() > 40);
        ObjectTemplate* t = templates[number(w[1]) % templates.size()];
        const bool placed = w[3] != "-";
        const Mat4 place = placed ? mat_at(w, 3) : Mat4::getIdentity();
        note("= made ", m->createObject(t, flag_word(w[2]), placed ? &place : 0)->getObjectId());
        return;
    }
    if (op == "tick") { WorldPref::mTickCount = flag_word(w[1]); return; }
    if (op == "level") { level_loaded = w[1] == "1"; return; }
    if (op == "coop") { settings->stringSet("GSGameMode", w[1] == "1" ? "gpm_coop" : "gpm_cq"); return; }
    if (op == "precache") { ObjectTemplate::setIsPreCaching(w[1] == "1"); return; }
    if (op == "drops") { drops[0] = w[1] == "-" ? "" : w[1]; drops[1] = w[2] == "-" ? "" : w[2]; return; }
    if (op == "camera")
    {
        const Vec3 p = vec_at(w, 1);
        camera.m[12] = p.x; camera.m[13] = p.y; camera.m[14] = p.z;
        far_plane = from_bits(w[4]);
        field_of_view = from_bits(w[5]);
        return;
    }
    if (op == "arm") { steps.push_back(step.substr(4)); return; }
    if (op == "event" || op == "nextevent")
    {
        const string& about = op == "event" ? w[4] : w[3];
        void* data = 0;
        if (about[0] == '#') data = reinterpret_cast<void*>(intptr_t(number(about.substr(1))) * 2 + 1);
        else if (about != "-") { data = pick(about); SKIP_IF(!data); }
        const EventCategory category = EventCategory(number(w[1]));
        if (op == "event") note("= waits ", eventManager->postEvent(category, flag_word(w[2]), data, from_bits(w[3])));
        else note("= waits ", eventManager->postEventNextUpdate(category, flag_word(w[2]), data));
        return;
    }
    if (op == "listen" || op == "unlisten")
    {
        SKIP_IF(inside);
        Listener*& l = listeners[number(w[2])];
        if (!l) { l = new Listener; l->number = number(w[2]); }
        if (op == "listen") eventManager->registerEventHandler(EventCategory(number(w[1])), l, number(w[3]));
        else note("= listened ", eventManager->unregisterEventHandler(EventCategory(number(w[1])), l));
        return;
    }
    if (op == "events") { SKIP_IF(inside); eventManager->processEvents(from_bits(w[1])); return; }
    if (op == "forget") { SKIP_IF(inside); note("= forgot ", eventManager->removeEvent(flag_word(w[1]))); return; }
    if (op == "update") { SKIP_IF(inside); m->updateObjects(from_bits(w[1]), UpdateFreqencyType(number(w[2])), 0); return; }
    if (op == "frame") { SKIP_IF(inside); m->handleFrameUpdates(from_bits(w[1])); return; }
    if (op == "grid") { SKIP_IF(inside); m->updateObjectsInGrid(); return; }
    if (op == "flush") { SKIP_IF(inside); m->destroyObjects(); return; }
    if (op == "clear") { SKIP_IF(inside); steps.clear(); m->deleteAllRegisteredObjects(); return; }
    if (op == "find") { note("= found ", number_of(m->getObjectFromNameHash(w[1]))); return; }
    if (op == "netdrop")
    {
        const unsigned short id = flag_word(w[1]);
        SKIP_IF(!number_of(network->getObject(id)));
        network->removeNetworkable(id);
        return;
    }
    if (op == "netfind") { note("= found ", number_of(network->getObject(flag_word(w[1])))); return; }
    if (op == "all")
    {
        vector<IObject*> v;
        ObjectPredicator* const p = predicator(w[1]);
        for (const auto& o : m->m_allRegisteredObjects) if (p->predicate(o.second)) v.push_back(o.second);
        list(v);
        return;
    }
    if (op == "ingrid")
    {
        vector<IObject*> v;
        for (const auto& o : m->getAllObjectsFromGrid()) v.push_back(o.second);
        list(v);
        return;
    }
    static WeakPtr<IObject> weak[4];
    if (op == "new") { for (auto& slot : weak) slot = WeakPtr<IObject>(); return; }
    if (op == "look") { note("= weak ", number_of(weak[number(w[1])].get())); return; }
    if (op[0] == 'p' && op[1] == '-') { play_players(w); return; }

    IObject* const o = pick(op == "weak" ? w[2] : op == "active" && w[1] == "-" ? "0" : w[1]);
    if (op == "active" && w[1] == "-") { m->setActiveObject(0); return; }
    SKIP_IF(!o);

    if (op == "weak") { SKIP_IF(inside); weak[number(w[1])] = o->getWeakPtr(); return; }
    if (op == "active") { m->setActiveObject(o); return; }
    if (op == "place") { out.push_back("= place " + show(o->getAbsoluteTransformation())); return; }
    if (op == "back") { out.push_back("= back " + show(o->getInvAbsoluteTransformation())); return; }
    if (op == "within") { out.push_back("= within " + show(o->getRelativeTransformation())); return; }
    if (op == "seen") { note("= seen ", bits(o->getVisualBoundingRadius())); return; }
    if (op == "hit") { note("= hit ", bits(o->getPhysicBoundingRadius())); return; }
    if (op == "root") { note("= root ", getRootParent(o)->getObjectId()); return; }
    if (op == "seat")
    {
        Bundle* b = o->getTemplate()->queryInterface(IID_IBundleTemplate) ? static_cast<Bundle*>(o) : 0;
        out.push_back("= seat " + show(b ? *b->getBundleTransformation() : Mat4::getIdentity()));
        return;
    }
    if (op == "from") { vector<IObject*> v; addChildObjects(o, v, predicator(w[2])); list(v); return; }
    if (op == "children") { vector<IObject*> v; getChilds(o, v, predicator(w[2]), w[3] == "-" ? 0 : predicator(w[3])); list(v); return; }
    if (op == "first")
    {
        const unsigned id = class_id(w[2]);
        note("= first ", number_of(findFirstMatchingChild(o, id == CID_LightSourceTemplate ? CID_LightSource : id)));
        return;
    }
    if (op == "named") { note("= named ", number_of(findObjectWithName(o, w[2]))); return; }
    if (op == "above") { note("= above ", number_of(findClosestParentHavingNetworkable(o))); return; }

    const bool asleep = flags_of(o) & 0x20;
    if (op == "kill") { SKIP_IF((inside && !deep) || pooled_below(o)); o->destroy(true); return; }
    if (op == "drop")
    {
        SKIP_IF((inside && !deep) || asleep || (!o->m_objectCacheId && pooled_below(o)));
        m->destroyObject(o);
        return;
    }
    SKIP_IF(asleep);
    if (op == "add")
    {
        IObject* const c = pick(w[2]);
        SKIP_IF((inside && !deep) || c == o || o->isObjectDestroyed() || c->isObjectDestroyed() || flags_of(c) & 0x20
                || c->getObjectInDestroyList() || c->getParent() == o || (!o->m_objectCacheId && pooled_below(c)));
        for (IObject* p = o; p; p = p->getParent()) SKIP_IF(p == c || p->getTemplate() == c->getTemplate());
        o->addChild(c);
        return;
    }
    if (op == "detach")
    {
        SKIP_IF((inside && !deep) || !o->getParent() || (o->isObjectDestroyed() && !o->getObjectInDestroyList()));
        o->getParent()->removeChild(o);
        return;
    }
    if (op == "flags") { o->updateFlags(flag_word(w[2]), flag_word(w[3])); return; }
    if (op == "below") { static_cast<Object*>(o)->updateFlagsRecursive(flag_word(w[2]), flag_word(w[3])); return; }
    if (op == "off") { o->setDisableChildren(w[2] == "1"); return; }
    if (op == "noai")
    {
        SKIP_IF((inside && !deep) || (w[2] == "1" && pooled_below(o)));
        o->setNotInAI(w[2] == "1");
        return;
    }
    if (op == "pos") { o->setAbsolutePosition(vec_at(w, 2)); return; }
    if (op == "abs") { o->setAbsoluteTransformation(mat_at(w, 2)); return; }
    if (op == "relpos") { o->setRelativePosition(vec_at(w, 2)); return; }
    if (op == "rel") { o->setRelativeTransformation(mat_at(w, 2)); return; }
    if (op == "name") { o->setName(w[2]); return; }
    if (op == "input") { o->setInputId(char(number(w[2]))); return; }
    if (op == "childid") { o->setChildId(char(number(w[2]))); return; }
    if (op == "set")
    {
        if (w[2] == "layer") o->setLayer(number(w[3]));
        if (w[2] == "layerid") static_cast<Object*>(o)->setLayerId(number(w[3]));
        if (w[2] == "group") o->setGroup(number(w[3]));
        if (w[2] == "over") o->setIsOvergrowth(w[3] == "1");
        if (w[2] == "tickgroup") o->setUpdateFrequencyType(UpdateFreqencyType(number(w[3])));
        if (w[2] == "second") o->setAbsolutePositionSecondary(vec_at(w, 3));
        if (w[2] == "turn") o->setRotationSecondary(vec_at(w, 3));
        return;
    }
    if (op == "tell") { o->handleMessage(TemplateMessage(number(w[2])), 0, false); return; }
    if (op == "post") { m->postMessage(o, TemplateMessage(number(w[2])), from_bits(w[3])); return; }
    if (op == "unpost") { m->removeAllMessagesTo(o); return; }

    SKIP_IF(inside);
    const bool explodes = o->getTemplate()->queryInterface(IID_IBundleTemplate)
        && static_cast<const BundleTemplate*>(o->getTemplate())->m_explodePartAtDestroy;
    if (op == "node")
    {
        SKIP_IF(explodes);
        o->setComponent(IID_IPhysicsNode, w[2] == "1" ? as<IBase>(stand_in(node_table(), 1000 + o->getObjectId())) : 0);
        return;
    }
    if (op == "response") { o->setComponent(IID_IResponsePhysics, w[2] == "1" ? as<IBase>(stand_in(response_table(), 2000 + o->getObjectId())) : 0); return; }
    if (op == "mesh") { o->setComponent(IID_ICollisionMesh, w[2] == "-" ? 0 : as<IBase>(stand_in(mesh_table(), 0, o, from_bits(w[2])))); return; }
    if (op == "armour") { o->setComponent(IID_IArmorGLComp, w[2] == "-" ? 0 : as<IBase>(stand_in(armour_table(), number(w[2])))); return; }
    if (op == "net")
    {
        SKIP_IF(o->getNetworkable() && o->getNetworkable()->m_networkableId);
        o->setComponent(io::IID_INetworkable, w[2] == "1" ? new Net(o) : 0);
        return;
    }
    if (op == "part") { Part* p = new Part(flag_word(w[2]), w[3] == "1"); o->setComponent(p->id, p); return; }
    if (op == "unpart") { o->setComponent(flag_word(w[2]), 0); return; }
    if (op == "netadd")
    {
        const unsigned short wanted = flag_word(w[2]);
        SKIP_IF(o->getParent() && o->getTemplate()->getClassID() != CID_PlayerControlObjectTemplate);
        SKIP_IF(o->getNetworkable() && o->getNetworkable()->m_networkableId);
        for (const auto& known : network->getObjectMap()) SKIP_IF(wanted && known.first >= wanted && known.first <= wanted + 40);
        vector<IPlayerControlObject*> seats;
        network->getAllPlayerControlObjects(o, seats);
        for (IPlayerControlObject* s : seats)
        {
            IObject* p = static_cast<IObject*>(s->queryInterface(IID_IObject));
            SKIP_IF(!p->getNetworkable() || p->getNetworkable()->m_networkableId);
        }
        // The C++ keeps the first tree it sees of each template as the plan for all, and reads past it for a larger one.
        network->m_networkedTemplates.clear();
        note("= known as ", network->addObject(o, wanted));
        return;
    }
    fprintf(stderr, "line %d: unknown step %s\n", line_number, step.c_str());
    exit(2);
}

static string join(const string& name, const vector<unsigned>& numbers)
{
    string s = name;
    for (size_t i = 0; i < numbers.size(); ++i) s += text(i ? ",%u" : "%u", numbers[i]);
    return s;
}
static vector<unsigned> keys(const std::map<unsigned, IObject*>& m)
{
    vector<unsigned> v;
    for (const auto& e : m) v.push_back(e.first);
    return v;
}
static uint64_t bits(double d) { uint64_t n; memcpy(&n, &d, 8); return n; }

static void print_objects()
{
    ObjectManager* const m = objectManager;
    vector<unsigned> leaving;
    for (IObject* o : *m->m_currentDestroyList) leaving.push_back(number_of(o));
    string s = text("M %u", m->m_newId) + join(" updating=", keys(m->m_updateObjects)) + join(" framing=", keys(m->m_frameUpdateObjects))
        + join(" leaving=", leaving) + text(" refresh=%zu active=%u tick=%u closed=%d clock=%lu", m->m_objectsToUpdateInGrid.size(),
        number_of(m->m_activeObject), m->m_clientUpdateTick, m->m_gridCullerOptimized, bits(m->m_lastMessageCheckTime));
    for (auto& e : m->m_messages) s += text(" %lu:%u:%d", bits(e.time), number_of(e.target.get()), int(e.message));
    out.push_back(s);
    s = text("P %u", m->m_objectCache->m_cacheIdCounter);
    for (const auto& pool : m->m_objectCache->m_pools)
    {
        s += text(" %u=", pool.first);
        for (const auto& e : pool.second) s += text("%u:%u,", e.first, number_of(e.second));
    }
    out.push_back(s);
    s = text("N %u", network->m_idCounter);
    for (const auto& e : network->getObjectMap()) s += text(" %u:%u", e.first, number_of(e.second));
    out.push_back(s);
    s = text("E %u %u %lu", eventManager->m_nextEventId, eventManager->m_updateCount, bits(eventManager->m_time));
    for (EventNode* e = eventManager->m_pendingEvents; e; e = e->m_next)
        s += text(" %u:%lu:%d:%u", e->m_eventId, bits(e->m_time), int(e->m_category), static_cast<NotificationEventNode*>(e)->m_id);
    out.push_back(s);
    s = "T";
    for (ObjectTemplate* t : templates)
    {
        SimpleObjectTemplate* simple = static_cast<SimpleObjectTemplate*>(t->queryImplementation(CID_SimpleObjectTemplate));
        s += text(" %u:%u", t->m_flags, bits(simple ? simple->m_floaterMod : 1.0f));
    }
    out.push_back(s);
    for (const auto& e : m->m_allRegisteredObjects)
    {
        Object* const o = static_cast<Object*>(e.second);
        s = text("O %u %s f=%u p=%u,%u,%u,%u", o->m_objectId, o->getTemplate()->getName().c_str(), o->m_flags, number_of(o->m_parent),
                 number_of(o->m_sibling), number_of(o->m_child), number_of(o->m_cachedRootParent));
        s += " at=" + show(o->m_absoluteTransformation);
        s += " back=" + (o->m_invertedAbsoluteTransformation ? show(*o->m_invertedAbsoluteTransformation) : string("-"));
        s += " in=" + (o->m_relativeTransformation ? show(*o->m_relativeTransformation) : string("I"));
        s += " two=" + show(o->m_absolutePositionSecondary) + "," + show(o->m_rotationSecondary);
        s += text(" r=%u,%u", bits(o->m_visualBoundingRadius), bits(o->m_physicBoundingRadius)) + " parts=";
        for (const auto& p : o->m_components) s += text("%u:%d,", p.first, static_cast<Part*>(p.second.get())->updates);
        s += " name=" + o->m_name;
        s += text(" often=%d,%d pool=%u,%u ids=%d,%d,%d,%d,%d is=%d%d%d%d%d%d", o->m_updateFrequency, int(o->m_updateFrequencyType),
                  o->m_objectCacheId, o->m_cacheFlags, o->m_inputId, o->m_childId, o->m_layerId, o->m_layer, o->m_group,
                  o->m_isObjectDestroyed, o->m_objectInDestroyList, o->m_isOvergrowth, o->m_notInAI, o->m_disableChildren,
                  o->m_gridRefreshQueued);
        const Spot* spot = static_cast<Spot*>(o->m_gridCullerObject);
        s += spot ? text(" spot=%d,", spot->list) + show(spot->place) + text(",%u", bits(spot->radius)) : string(" spot=-");
        const auto id = [](void* part, uint64_t none) { return part ? static_cast<StandIn*>(part)->number : none; };
        s += text(" has=%lu,%lu,%lu,%d", id(o->m_physicsNode, 0), id(o->m_responsePhysics, 0), id(o->m_armorComponent, 0),
                  o->m_networkable ? int(o->m_networkable->m_networkableId) : -1);
        s += o->m_collisionMesh ? text(",%u", bits(static_cast<StandIn*>(o->m_collisionMesh)->radius)) : string(",-");
        out.push_back(s);
    }
}

// Players.

struct Person
{
    void** table;
    int index, id; string name; int team, squad; bool commander, leader, bot, remote, connected; double time;
    unsigned invited; PlayerScoreData* score; bool alive;
};
static vector<Person*> people;
static Table& person_table()
{
    static Table t;
    t.on(&world::IPlayer::getId, +[](Person* p) { return p->id; })
        .on(&world::IPlayer::setName, +[](Person* p, const string& name) { p->name = name; })
        .on(&world::IPlayer::getName, +[](Person* p) { return &p->name; })
        .on(&world::IPlayer::getTeam, +[](Person* p) { return p->team; })
        .on(&world::IPlayer::getSquadId, +[](Person* p) { return p->squad; })
        .on(&world::IPlayer::getIsCommander, +[](Person* p) { return p->commander; })
        .on(&world::IPlayer::getIsSquadLeader, +[](Person* p) { return p->leader; })
        .on(&world::IPlayer::getIsAIPlayer, +[](Person* p) { return p->bot; })
        .on(&world::IPlayer::getIsRemote, +[](Person* p) { return p->remote; })
        .on(&world::IPlayer::getIsConnected, +[](Person* p) { return p->connected; })
        .on(&world::IPlayer::getTimeConnected, +[](Person* p) { return p->time; })
        .on(&world::IPlayer::getIsInvitedToSquad, +[](Person* p, int squad) { return (p->invited >> squad & 1) != 0; })
        .on(&world::IPlayer::getScoreData, +[](Person* p) { return p->score; });
    return t;
}
static void make_person(void* at, int id)
{
    Person* p = new (at) Person{};
    p->table = person_table().slots;
    p->index = people.size();
    p->id = id;
    p->team = -1;
    p->time = -1;
    p->score = static_cast<PlayerScoreData*>(calloc(1, sizeof(PlayerScoreData)));
    p->alive = true;
    people.push_back(p);
}
// PlayerManager also makes the manager of explosion effects, which stays empty here.
extern "C" void _ZN4dice3hfe5world33CPersistentExplosionEffectManagerC1Ev(void*) {}
// PlayerManager::createPlayer makes a real Player, whose own code belongs to a later part.
extern "C" void _ZN4dice3hfe6PlayerC1EiPNS0_5world33CPersistentExplosionEffectManagerE(void* at, int id, void*)
{
    static_assert(sizeof(dice::hfe::Player) >= sizeof(Person), "a stand-in has to fit where the player is made");
    make_person(at, id);
}
static int index_of(world::IPlayer* player)
{
    for (Person* p : people) if (reinterpret_cast<world::IPlayer*>(p) == player && p->alive) return p->index;
    return -1;
}
static void print_list(const string& name, const std::list<world::IPlayer*>& players)
{
    string s = name;
    for (world::IPlayer* p : players) s += text(" %d", index_of(p));
    out.push_back(s);
}
static void print_players()
{
    PlayerManager* const m = playerManager;
    string s = text("A %d %d by=", index_of(m->m_activePlayer), index_of(m->m_localHumanPlayer));
    for (const auto& e : m->m_playersById) s += text("%d:%d,", e.first, index_of(e.second));
    s += " away=";
    for (const auto& e : m->m_inactivePlayers) s += text("%d:%d,", e.first, index_of(e.second));
    out.push_back(s);
    print_list("playing", m->m_players);
    for (Person* p : people)
        if (p->alive)
            out.push_back(text("p %d %d %s %d %d %d%d%d%d%d %u %d %d %d %d found=%d", p->index, p->id, p->name.c_str(), p->team, p->squad,
                               p->commander, p->leader, p->bot, p->remote, p->connected, p->invited, p->score->m_score,
                               p->score->m_field08, p->score->m_field10, p->score->m_rank, index_of(m->getPlayerFromName(p->name))));
}
static void play_players(const Words& w)
{
    PlayerManager* const m = playerManager;
    const string op = w[0].substr(2);
    const auto player = [](Person* p) { return reinterpret_cast<world::IPlayer*>(p); };
    if (op == "make") { make_person(new char[sizeof(Person)], number(w[1])); people.back()->name = w[2]; return; }
    if (op == "create") { note("= player ", index_of(m->createPlayer(0, w[2], number(w[1]))) + 1); return; }
    if (op == "dropid") { m->removePlayerId(number(w[1])); return; }
    if (op == "away") { note("= away ", m->deactivatePlayer(number(w[1]))); return; }
    if (op == "back") { note("= back ", m->reactivatePlayer(number(w[1]))); return; }
    if (op == "name") { note("= player ", index_of(m->getPlayerFromName(w[1])) + 1); return; }
    if (op == "id") { note("= player ", index_of(m->getPlayerFromId(number(w[1]))) + 1); return; }
    if (op == "text") { note("= player ", index_of(m->getPlayerFromIdString(w.size() > 1 ? w[1] : "")) + 1); return; }
    if (op == "after") { note("= player ", index_of(m->getNextPlayerFromId(number(w[1]))) + 1); return; }
    if (op == "lists")
    {
        const int team = number(w[1]), squad = number(w[2]);
        print_list("= score", m->getPlayersSortedByScore());
        print_list("= rank", m->getPlayersSortedByRank());
        print_list("= team", m->getPlayers(team));
        print_list("= team score", m->getPlayersSortedByScore(team));
        print_list("= team rank", m->getPlayersSortedByRank(team));
        print_list("= squad", m->getPlayersInSquad(team, squad));
        print_list("= squad score", m->getPlayersInSquadSortedByScore(team, squad));
        print_list("= squad rank", m->getPlayersInSquadSortedByRank(team, squad));
        print_list("= leaders", m->getTeamSquadLeaders(team));
        print_list("= invited", m->getInvitedPlayers(team, squad));
        out.push_back(text("= counts %d %d %d %d %d %d %d", m->getNumberOfPlayers(), m->getNumberOfHumanPlayers(),
                           m->getNumberOfAliveHumanPlayers(), m->getNrOfPlayerInTeam(team), m->getNrOfPlayerInSquads(team),
                           m->getNrOfPlayersInSquad(team, squad), m->getNrOfActiveSquads(team)));
        return;
    }
    vector<Person*> alive;
    for (Person* p : people) if (p->alive) alive.push_back(p);
    SKIP_IF(alive.empty());
    Person* const p = alive[number(w[1]) % alive.size()];
    if (op == "add") { m->addPlayer(player(p)); return; }
    if (op == "remove") { m->removePlayer(player(p)); return; }
    if (op == "local") { m->setLocalHumanPlayer(player(p)); return; }
    if (op == "rename") { note("= renamed ", m->renamePlayer(player(p), w[2])); return; }
    if (op == "delete")
    {
        bool known = m->m_activePlayer == player(p) || m->m_localHumanPlayer == player(p);
        for (world::IPlayer* q : m->m_players) known = known || q == player(p);
        for (const auto& e : m->m_playersById) known = known || e.second == player(p);
        for (const auto& e : m->m_inactivePlayers) known = known || e.second == player(p);
        for (Person* q : people) known = known || (q->alive && m->getPlayerFromName(q->name) == player(p));
        SKIP_IF(known);
        p->alive = false;
        return;
    }
    if (op == "set")
    {
        const int v = number(w[3]);
        if (w[2] == "team") p->team = v;
        if (w[2] == "squad") p->squad = v;
        if (w[2] == "commander") p->commander = v;
        if (w[2] == "leader") p->leader = v;
        if (w[2] == "invited") p->invited ^= 1u << v;
        if (w[2] == "bot") p->bot = v;
        if (w[2] == "remote") p->remote = v;
        if (w[2] == "connected") p->connected = v;
        if (w[2] == "time") p->time = v * 0.5;
        if (w[2] == "score") p->score->m_score = v;
        if (w[2] == "kills") p->score->m_field08 = v;
        if (w[2] == "deaths") p->score->m_field10 = v;
        if (w[2] == "rank") p->score->m_rank = v;
        return;
    }
    fprintf(stderr, "line %d: unknown player step %s\n", line_number, op.c_str());
    exit(2);
}

// The scenario's own templates and a fresh set of managers.

static void declare(const Words& w)
{
    if (w[0] == "template")
    {
        const Extra extra = {class_id(w[3]), w[7] == "1", w[8] == "1", w[9] == "-" ? 0 : from_bits(w[9]), w[9] != "-"};
        ObjectTemplate* t;
        SimpleObjectTemplate* simple = 0;
        if (w[1] == "P") { auto* p = new PlainTemplate; p->extra = extra; t = p; }
        else if (w[1] == "S") { auto* p = new TestedTemplate<SimpleObjectTemplate, SimpleObject>; p->extra = extra; t = simple = p; }
        else
        {
            auto* p = new TestedTemplate<BundleTemplate, Bundle>;
            p->extra = extra;
            p->m_explodePartAtDestroy = w[14] == "1";
            t = simple = p;
        }
        t->m_templateName = w[2];
        t->m_flags = flag_word(w[4]);
        t->m_specialMaterials = flag_word(w[10]);
        if (simple)
        {
            simple->m_physicsFlags = number(w[5]);
            simple->m_physicsFrequency = number(w[6]);
            simple->m_relativePositionOffset = vec_at(w, 11);
        }
        templates.push_back(t);
        t->m_templateId = templates.size();
        return;
    }
    if (w[0] == "tpart") { PartTemplate* p = new PartTemplate(flag_word(w[1]), w[2] == "1"); templates.back()->setComponent(p->id, p); return; }
    BundleTemplate* b = static_cast<BundleTemplate*>(templates.back());
    b->addTemplate(w[1]);
    b->setInputId(number(w[2]), BundleTemplate::mActiveMemberId);
    b->setTransformation(mat_at(w, 3), BundleTemplate::mActiveMemberId);
}

static void start_again()
{
    if (objectManager)
    {
        steps.clear();
        objectManager->deleteAllRegisteredObjects();
        out.clear();
    }
    templates.clear();
    listeners.clear();
    people.clear();
    drops.assign(2, "");
    level_loaded = false;
    settings->stringSet("GSGameMode", "gpm_cq");
    ObjectTemplate::setIsPreCaching(false);
    WorldPref::mTickCount = 0;
    camera = Mat4::getIdentity();
    far_plane = field_of_view = 1;
    lists_made = 0;
    memset(spots, 0, sizeof spots);
    eventManager = new EventManager;
    for (int category = 0; category < 12; ++category)
        for (unsigned id = 0; id < 40; ++id) eventManager->registerEvent(EventCategory(category), id, "event");
    network = new io::NetworkManager;
    // It only listens for changed settings, and an event nobody hears must not wait.
    eventManager->unregisterEventHandler(ECCore, network);
    objectManager = Object::mObjectManager = new ObjectManager;
    playerManager = new PlayerManager;
}

static void stopped(int signal)
{
    fprintf(stderr, "the C++ stopped with signal %d at line %d: %s\n", signal, line_number, current_line.c_str());
    for (const string& s : out) fprintf(stderr, "  %s\n", s.c_str());
    _exit(3);
}

static int objects_unused_main(int argc, char** argv)
{
    std::signal(SIGABRT, stopped);
    std::signal(SIGSEGV, stopped);

    static Table class_table, decals, renderer, view, logic, names, templates_table;
    class_table.on(static_cast<IBase* (ClassManager::*)(unsigned, unsigned, IBase*)>(&ClassManager::createInstance),
                   +[](void*, unsigned, unsigned, IBase*) { return new_list(); })
        .on(&ClassManager::getSingleton, +[](void*, const string&) { return stand_in(decals); });
    classManager = as<ClassManager>(stand_in(class_table));
    view.on(&dx9rend::IRenderView::getFarPlane, +[](void*) { return far_plane; })
        .on(&dx9rend::IRenderView::getFov, +[](void*) { return field_of_view; })
        .on(&dx9rend::IRenderView::getViewMatrixPtr, +[](void*) { return &camera; });
    renderer.on(&dx9rend::IRenderer::getRenderView, +[](void*) { return stand_in(view); });
    g_renderer = as<IBase>(stand_in(renderer));
    logic.on(&IGameLogic::isLevelLoaded, +[](void*) { return level_loaded; })
        .on(&IGameLogic::getTeamDropVehicle, +[](void*, int team) { return &drops[team - 1]; });
    gameLogic = as<IGameLogic>(stand_in(logic));
    templates_table.on(static_cast<IObjectTemplate* (ObjectTemplateManager::*)(const string&) const>(&ObjectTemplateManager::getTemplate), &find_template);
    objectTemplateManager = as<ObjectTemplateManager>(stand_in(templates_table));
    physicsNodeManager = as<PhysicsNodeManager>(stand_in(node_manager_table()));
    responsePhysicsManager = as<ResponsePhysicsManager>(stand_in(response_manager_table()));
    SingletonServer::m_iNametagManager = as<INametagManager>(stand_in(names));
    settings = new SettingsRepostitory;
    settings->boolSet("GSUseObjectCache", !strcmp(argv[1], "pool"));

    std::ifstream script(argv[2]);
    string line;
    bool with_players = false;
    while (std::getline(script, line))
    {
        ++line_number;
        if (line == "new") { start_again(); with_players = false; }
        const Words w = split(line, ' ');
        if (w[0] == "template" || w[0] == "tpart" || w[0] == "entry") { declare(w); continue; }
        run(line, 0);
        if (line.compare(0, 2, "p-") == 0) with_players = true;
        if (with_players) print_players(); else print_objects();
        for (const string& s : out) { fputs(s.c_str(), stdout); fputc('\n', stdout); }
        out.clear();
    }
    return argc != 3;
}

// ---------------------------------------------------------------------------
// Camera checker. Reads a script of camera steps and prints every compared field after each step.
// checks/programs/check_camera plays the same script in Blood and must print the same.

using namespace dice::hfe::world;
using namespace dice::anim;

static CameraTemplate* ck_template;
static Camera* ck_cam;
static FreeCamera* ck_free;
static OverheadCamera* ck_over;
static IObject* ck_root;
static IObject* ck_child;
static float ck_root_radius;
static ObjectTemplate* ck_root_template;
static ObjectTemplate* ck_child_template;
static double ck_exact_time;
static float ck_height, ck_water;
static int ck_map_dim = 0;

static Table& ck_system_table()
{
    static Table t;
    t.on(&System::getExactTime, +[](void*) -> double { return ck_exact_time; });
    return t;
}
static Table& ck_heightmap_table();
static Table& ck_terrain_table();
static Table& ck_hm_table();
static IHeightmap* ck_hm_obj()
{
    static StandIn* h = stand_in(ck_hm_table(), 0);
    return as<IHeightmap>(h);
}
static Table& ck_hm_table()
{
    static Table t;
    t.on(&IHeightmap::getSize, +[](void*, int& x, int& z) { x = ck_map_dim; z = ck_map_dim; });
    return t;
}
static Table& ck_heightmap_table()
{
    static Table t;
    t.on(static_cast<IHeightmap* (IHeightmapCluster::*)() const>(&IHeightmapCluster::getPrimaryHeightmap),
         +[](void*) -> IHeightmap* { return ck_hm_obj(); });
    t.on(static_cast<TerrainContactHeight (IHeightmapCluster::*)(float, float) const>(&IHeightmapCluster::getHeightInWorldCoords),
         +[](void*, float, float) -> TerrainContactHeight { return ck_height; });
    t.on(static_cast<TerrainContactHeight (IHeightmapCluster::*)(const Vec3&) const>(&IHeightmapCluster::getHeightInWorldCoords),
         +[](void*, const Vec3&) -> TerrainContactHeight { return ck_height; });
    t.on(static_cast<float (IHeightmapCluster::*)(float, float) const>(&IHeightmapCluster::getWaterLevelInWorldCoords),
         +[](void*, float, float) -> float { return ck_water; });
    t.on(static_cast<float (IHeightmapCluster::*)(const Vec3&) const>(&IHeightmapCluster::getWaterLevelInWorldCoords),
         +[](void*, const Vec3&) -> float { return ck_water; });
    return t;
}
static Table& ck_player_interface_table()
{
    static Table t;
    t.on(&world::IPlayer::getTracePlayerId, +[](void*) { return -1; });
    t.on(&world::IPlayer::getIsAlive, +[](void*) { return false; });
    t.on(&world::IPlayer::getVehicle, +[](void*) -> IObject* { return 0; });
    t.on(&world::IPlayer::getTeam, +[](void*) { return 0; });
    t.on(&world::IPlayer::getId, +[](void*) { return -2; });
    return t;
}
static Table& ck_logic_table()
{
    static Table t;
    t.on(&IGameLogic::isLevelLoaded, +[](void*) { return false; });
    t.on(&IGameLogic::isServer, +[](void*) { return true; });
    t.on(&IGameLogic::getGameStatus, +[](void*) { return 0; });
    return t;
}

static string ck_mat(const Mat4& m)
{
    string s;
    for (int i = 0; i < 16; ++i) s += text(i ? ",%u" : "%u", bits(m.m[i]));
    return s;
}
static string ck_vec(const Vec3& v) { return text("%u,%u,%u", bits(v.x), bits(v.y), bits(v.z)); }
static string ck_f(float f) { return text("%u", bits(f)); }


static Vec3 ck_velocity, ck_acceleration;
static Table& ck_node_table()
{
    static Table t;
    t.on(&IPhysicsNode::getPositionalSpeed, +[](void*) -> const Vec3& { return ck_velocity; })
        .on(&IPhysicsNode::getPositionalAcceleration, +[](void*) -> const Vec3& { return ck_acceleration; });
    return t;
}
static Table& ck_player_table()
{
    static Table t;
    t.on(&world::IPlayer::getTracePlayerId, +[](void*) { return -1; })
        .on(&world::IPlayer::getId, +[](StandIn* s) -> int { return int((uint32_t)s->number); })
        .on(&world::IPlayer::getTeam, +[](StandIn* s) -> int { return int((s->number >> 32) & 0xffff); })
        .on(&world::IPlayer::getIsAlive, +[](StandIn* s) -> bool { return ((s->number >> 48) & 1) != 0; })
        .on(&world::IPlayer::getIsAIPlayer, +[](StandIn* s) -> bool { return ((s->number >> 49) & 1) != 0; });
    return t;
}
static WeakPtr<world::IPlayer>::Ctrl* ck_occupant;
static world::IPlayer* ck_make_player(int id, int team, bool alive, bool ai)
{
    uint64_t n = (uint32_t)id | ((uint64_t)(team & 0xffff) << 32) | ((uint64_t)(alive ? 1 : 0) << 48) | ((uint64_t)(ai ? 1 : 0) << 49);
    return as<world::IPlayer>(stand_in(ck_player_table(), n));
}

static void ck_show()
{
    string s;
    if (ck_cam)
    {
        s = text("cam view=%d prev=%d saved=%d fov=%s chase=%s cdist=%s ftime=%s frames=%zu def=%s ahead=%s origin=%s",
                 ck_cam->m_viewMode, ck_cam->m_previousViewMode, ck_cam->m_savedViewMode, ck_f(ck_cam->getActiveFOV()).c_str(),
                 ck_vec({ck_cam->m_chaseRotation.x, ck_cam->m_chaseRotation.y, ck_cam->m_chaseRotation.z}).c_str(),
                 ck_f(ck_cam->m_chaseDistance).c_str(), ck_f(ck_cam->m_frameTime).c_str(), ck_cam->m_traceBuffer.size(),
                 ck_mat(ck_cam->m_defaultTransformation).c_str(), ck_vec(ck_cam->m_traceAhead).c_str(),
                 ck_vec(ck_cam->m_traceOrigin).c_str());
        s += text(" d200=%d d204=%d f208=%s rec=%d extern=%s", ck_cam->m_dword200, ck_cam->m_dword204,
                  ck_f(ck_cam->m_float208).c_str(), int(ck_cam->m_recordingValid), ck_mat(ck_cam->m_externCameraTrans).c_str());
        s += text(" recoil=%s,%s,%d,%s,%s expl=%s,%s,%s,%s speed=%s,%s sol=%s,%s,%s,%s phases=%s,%s",
                  ck_f(ck_cam->m_cameraRecoilX).c_str(), ck_f(ck_cam->m_cameraRecoilY).c_str(),
                  int(ck_cam->m_updateCameraRecoil), ck_f(ck_cam->m_recoilImpulseSpeed).c_str(),
                  ck_f(ck_cam->m_recoilImpulseSize).c_str(), ck_f(ck_cam->m_explosionShakePeak).c_str(),
                  ck_f(ck_cam->m_explosionShakeTimeRemaining).c_str(), ck_f(ck_cam->m_explosionShakeMagnitude).c_str(),
                  ck_f(ck_cam->m_explosionShakeRoll).c_str(), ck_f(ck_cam->m_speedShakeTime).c_str(),
                  ck_f(ck_cam->m_speedShakeRoll).c_str(), ck_f(ck_cam->m_soldierShakeX).c_str(),
                  ck_f(ck_cam->m_soldierShakeY).c_str(), ck_f(ck_cam->m_soldierShakeRoll).c_str(),
                  ck_f(ck_cam->m_soldierShakePitch).c_str(), ck_f(ck_cam->m_closeVehicleShakePhaseX).c_str(),
                  ck_f(ck_cam->m_closeVehicleShakePhaseY).c_str());
        if (!ck_cam->m_traceBuffer.empty())
        {
            s += " frame0=" + ck_vec(ck_cam->m_traceBuffer.front().position) + "," + ck_f(ck_cam->m_traceBuffer.front().time);
            s += " frameN=" + ck_vec(ck_cam->m_traceBuffer.back().position) + "," + ck_f(ck_cam->m_traceBuffer.back().time);
        }
    }
    if (ck_free)
    {
        s += text(" free view=%d follow=%d deathdir=%s radius=%s rot=%s target=%s anchor=%s wanted=%s trans=%s",
                  ck_free->m_viewMode, ck_free->m_followedPlayerId, ck_vec({ck_free->_dword250, ck_free->_dword254, ck_free->_float258}).c_str(),
                  ck_f(ck_free->_dword25C).c_str(),
                  ck_vec({ck_free->_vec260[0], ck_free->_vec260[1], ck_free->_vec260[2]}).c_str(),
                  ck_vec({ck_free->_vec270[0], ck_free->_vec270[1], ck_free->_vec270[2]}).c_str(),
                  ck_vec({ck_free->_vec280[0], ck_free->_vec280[1], ck_free->_vec280[2]}).c_str(),
                  ck_f(ck_free->_float27C).c_str(), ck_mat(*reinterpret_cast<Mat4*>(ck_free->m_transformation)).c_str());
        s += text(" b1f0=%d w=%s fov=%s", int(ck_free->_bool1F0), ck_f(ck_free->_float26C).c_str(), ck_f(ck_free->getActiveFOV()).c_str());
    }
    if (ck_over)
    {
        s += text(" over view=%d active=%d pan=%s defaultTeam=%d speed=%s fov=%s trans=%s",
                  ck_over->m_viewMode, int(ck_over->m_isActive), ck_vec({ck_over->m_panState[0], ck_over->m_panState[1], ck_over->m_panState[2]}).c_str(),
                  ck_over->m_defaultTeam, ck_f(ck_over->getMaxSpeed()).c_str(), ck_f(ck_over->getActiveFOV()).c_str(),
                  ck_mat(ck_over->getAbsoluteTransformation()).c_str());
        if (ck_root) s += " root=" + ck_mat(ck_root->getAbsoluteTransformation());
    }
    fputs(s.c_str(), stdout);
    fputc('\n', stdout);
}

static CameraSpring ck_spring_a, ck_spring_b;
static float ck_spring_pos, ck_spring_vel;
static string ck_spring_show(const CameraSpring& s)
{
    return text("%s|%s|%s|%s|%s|%s|%s,%s", ck_vec(s.amplitude).c_str(), ck_vec(s.zoomDamping).c_str(),
                ck_vec(s.stiffness).c_str(), ck_vec(s.move).c_str(), ck_vec(s.hit).c_str(), ck_vec(s.fire).c_str(),
                ck_f(s.look.x).c_str(), ck_f(s.look.y).c_str());
}
static Vec3 ck_read_vec(const Words& w, size_t i)
{
    Vec3 v = {from_bits(w[i]), from_bits(w[i + 1]), from_bits(w[i + 2])};
    return v;
}
static Mat4 ck_read_mat(const Words& w, size_t i)
{
    Mat4 m = Mat4::getIdentity();
    for (int k = 0; k < 12; ++k) m.m[k / 3 * 4 + k % 3] = from_bits(w[i + k]);
    return m;
}

static void ck_new()
{
    ck_cam = 0; ck_free = 0; ck_over = 0; ck_root = 0; ck_child = 0;
    ck_template = new CameraTemplate();
    ck_template->m_CVMInside = true; ck_template->m_CVMChase = true; ck_template->m_CVMFlyBy = true;
    ck_template->m_CVMTrace = false; ck_template->m_CVMExternTrace = false; ck_template->m_CVMFrontChase = true;
    ck_template->m_CVMNose = false;
    ck_template->m_worldFOV = 1.2f; ck_template->m_insideFOV = 1.2f;
    ck_template->m_followStiffness = 1.0f; ck_template->m_chaseDistance = -1.0f; ck_template->m_chaseAngle = 0.30000001f;
    ck_template->m_chaseOffset = {0, 0, 0}; ck_template->m_nosePos = {0, 0, 0};
    ck_template->m_cameraShakeSensitivity = 0.1f; ck_template->m_cameraShakeStartSpeed = 0.0f; ck_template->m_cameraShakeMaxSpeed = 0.0f;
    ck_template->m_toggleMouseLook = false;
    ck_height = 0; ck_water = 0; ck_map_dim = 0;
    ck_velocity = Vec3{0, 0, 0}; ck_acceleration = Vec3{0, 0, 0};
    ck_spring_a = CameraSpring(); ck_spring_b = CameraSpring();
    ck_spring_pos = 0.0f; ck_spring_vel = 0.0f;
}

static int ck_main(int argc, char** argv)
{
    std::signal(SIGABRT, stopped);
    std::signal(SIGSEGV, stopped);
    static Table class_table, decals, renderer, view, logic, names, templates_table;
    class_table.on(static_cast<IBase* (ClassManager::*)(unsigned, unsigned, IBase*)>(&ClassManager::createInstance),
                   +[](void*, unsigned, unsigned, IBase*) { return new_list(); })
        .on(&ClassManager::getSingleton, +[](void*, const string&) { return stand_in(decals); });
    classManager = as<ClassManager>(stand_in(class_table));
    logic = ck_logic_table();
    gameLogic = as<IGameLogic>(stand_in(logic));
    templates_table.on(static_cast<IObjectTemplate* (ObjectTemplateManager::*)(const string&) const>(&ObjectTemplateManager::getTemplate), &find_template);
    objectTemplateManager = as<ObjectTemplateManager>(stand_in(templates_table));
    physicsNodeManager = as<PhysicsNodeManager>(stand_in(node_manager_table()));
    responsePhysicsManager = as<ResponsePhysicsManager>(stand_in(response_manager_table()));
    SingletonServer::m_iNametagManager = as<INametagManager>(stand_in(names));
    settings = new SettingsRepostitory;
    eventManager = new EventManager;
    network = new io::NetworkManager;
    eventManager->unregisterEventHandler(ECCore, network);
    objectManager = Object::mObjectManager = new ObjectManager;
    playerManager = new PlayerManager;
    ck_pco_occupant = ck_make_player(-1, 0, true, false);
    g_system = as<System>(stand_in(ck_system_table()));
    serverInfo = new ServerInfo;
    serverInfo->m_block.allowNoseCam = 1;
    serverInfo->m_block.allowExternalViews = 1;
    heightmapCluster = as<IBase>(stand_in(ck_heightmap_table()));
    ObjectTemplate::setIsPreCaching(false);
    Object::mObjectManager = objectManager;

    std::ifstream script(argv[1]);
    string line;
    while (std::getline(script, line))
    {
        ++line_number;
        current_line = line;
        if (line.empty()) continue;
        const Words w = split(line, ' ');
        const string& op = w[0];
        if (op == "new") { ck_new(); }
        else if (op == "tset")
        {
            const string& f = w[1];
            auto b = [&](size_t i) { return from_bits(w[i]); };
            if (f == "inside") ck_template->m_CVMInside = w[2] == "1";
            else if (f == "chase") ck_template->m_CVMChase = w[2] == "1";
            else if (f == "flyby") ck_template->m_CVMFlyBy = w[2] == "1";
            else if (f == "trace") ck_template->m_CVMTrace = w[2] == "1";
            else if (f == "extern") ck_template->m_CVMExternTrace = w[2] == "1";
            else if (f == "front") ck_template->m_CVMFrontChase = w[2] == "1";
            else if (f == "nose") ck_template->m_CVMNose = w[2] == "1";
            else if (f == "worldfov") ck_template->m_worldFOV = b(2);
            else if (f == "insidefov") ck_template->m_insideFOV = b(2);
            else if (f == "stiff") ck_template->m_followStiffness = b(2);
            else if (f == "cdist") ck_template->m_chaseDistance = b(2);
            else if (f == "cangle") ck_template->m_chaseAngle = b(2);
            else if (f == "coffset") ck_template->m_chaseOffset = ck_read_vec(w, 2);
            else if (f == "nosepos") ck_template->m_nosePos = ck_read_vec(w, 2);
            else if (f == "mouselook") ck_template->m_toggleMouseLook = w[2] == "1";
            else if (f == "sensitivity") ck_template->m_cameraShakeSensitivity = b(2);
            else if (f == "shakestart") ck_template->m_cameraShakeStartSpeed = b(2);
            else if (f == "shakemax") ck_template->m_cameraShakeMaxSpeed = b(2);
            else if (f == "exacttime") ck_exact_time = from_bits(w[2]);
            else if (f == "allownose") serverInfo->m_block.allowNoseCam = w[2] == "1";
            else if (f == "allowexternal") serverInfo->m_block.allowExternalViews = w[2] == "1";
            else if (f == "ground") ck_height = b(2);
            else if (f == "water") ck_water = b(2);
            else if (f == "mapdim") ck_map_dim = number(w[2]);
        }
        else if (op == "root")
        {
            Mat4 m = ck_read_mat(w, 1);
            ck_root_template = new PlainTemplate;
            static_cast<PlainTemplate*>(ck_root_template)->extra.id = CID_ObjectTemplate;
            ck_root_template->m_templateName = "camera_root";
            Tested<Object>* r = new Tested<Object>(ck_root_template);
            r->m_flags &= ~0x20000001u;
            ck_root_radius = from_bits(w[13]);
            r->m_physicBoundingRadius = ck_root_radius;
            r->m_flags &= ~0x20000000u;
            r->setAbsoluteTransformation(m);
            static_cast<IObject*>(r)->m_physicsNode = stand_in(ck_node_table());
            ck_root = r;
        }
        else if (op == "child")
        {
            Mat4 m = ck_read_mat(w, 1);
            ck_child_template = new PlainTemplate;
            static_cast<PlainTemplate*>(ck_child_template)->extra.id = (w.size() > 13 && w[13] == "1") ? CID_SoldierTemplate : CID_PlayerControlObjectTemplate;
            ck_child_template->m_templateName = "camera_child";
            Tested<Object>* c = new Tested<Object>(ck_child_template);
            ck_root->addChild(c);
            c->setRelativeTransformation(m);
            ck_child = c;
        }
        else if (op == "cam")
        {
            if (w[1] == "vehicle")
            {
                ck_cam = static_cast<Camera*>(ck_template->createObject());
                if (ck_child) ((Object*)ck_child)->addChild(ck_cam);
                else if (ck_root) ((Object*)ck_root)->addChild(ck_cam);
            }
            else if (w[1] == "free")
            {
                auto* ft = new FreeCameraTemplate;
                ft->m_defaultFoV = 1.2f; ft->m_activeFoV = 1.2f;
                ck_free = new FreeCamera(ft);
                if (!ck_occupant) ck_occupant = new WeakPtr<world::IPlayer>::Ctrl{1, ck_make_player(-1, 0, true, false)};
                ck_free->m_occupingPlayer.m_ctrl = ck_occupant;
                if (ck_root) ((Object*)ck_root)->addChild(ck_free);
            }
            else if (w[1] == "overhead")
            {
                auto* ot = new OverheadCameraTemplate;
                ot->m_activeFOV = 2.3f; ot->m_speed = 10.0f; ot->m_height = 160.0f;
                ck_over = new OverheadCamera(ot);
                if (ck_root) ((Object*)ck_root)->addChild(ck_over);
            }
            if (ck_root)
            {
                ((Object*)ck_root)->m_physicBoundingRadius = ck_root_radius;
                ((Object*)ck_root)->m_flags &= ~0x20000000u;
            }
        }
        else if (op == "mode")
        {
            const int n = number(w[1]);
            const bool force = w[2] == "1";
            if (ck_cam) std::printf(" mode=%d", int(ck_cam->setViewMode(static_cast<CameraViewMode>(n), 0, force)));
            if (ck_free) { ck_free->m_viewMode = n; }
            if (ck_over) { ck_over->setViewMode(static_cast<CameraViewMode>(n), 0, force); }
        }
        else if (op == "trans")
        {
            const float dt = from_bits(w[1]);
            if (ck_cam) std::printf(" trans=%s", ck_mat(ck_cam->getTransformation(dt)).c_str());
            if (ck_free) std::printf(" trans=%s", ck_mat(ck_free->getTransformation(dt)).c_str());
            if (ck_over) std::printf(" trans=%s", ck_mat(ck_over->getTransformation(dt)).c_str());
        }
        else if (op == "fov")
        {
            if (ck_cam) std::printf(" fov=%s", ck_f(ck_cam->getActiveFOV()).c_str());
            if (ck_free) std::printf(" fov=%s", ck_f(ck_free->getActiveFOV()).c_str());
            if (ck_over) std::printf(" fov=%s", ck_f(ck_over->getActiveFOV()).c_str());
        }
        else if (op == "recoil") { ck_cam->addRecoilImpulse(from_bits(w[1]), from_bits(w[2])); }
        else if (op == "explode") { ck_cam->handleExplosion(from_bits(w[1])); }
        else if (op == "shake")
        {
            ck_velocity = ck_read_vec(w, 3);
            ck_cam->updateCameraShake(from_bits(w[1]));
        }
        else if (op == "updateview")
        {
            ck_cam->updateCameraView(w[1] == "1");
        }
        else if (op == "follow")
        {
            playerManager->m_players.clear();
            const int occ_id = number(w[2]), occ_team = number(w[3]);
            const int n = number(w[4]);
            for (int k = 0; k < n; ++k)
            {
                int base = 5 + k * 4;
                playerManager->m_players.push_back(ck_make_player(number(w[base]), number(w[base + 1]), w[base + 2] == "1", w[base + 3] == "1"));
            }
            if (!ck_occupant) ck_occupant = new WeakPtr<world::IPlayer>::Ctrl{1, 0};
            ck_occupant->target = ck_make_player(occ_id, occ_team, true, false);
            ck_free->m_occupingPlayer.m_ctrl = ck_occupant;
            ck_free->followNextPlayer(false);
        }
        else if (op == "closestrength")
        {
            Vec3 own = ck_read_vec(w, 1), other = ck_read_vec(w, 4);
            float dx = other.x - own.x, dy = other.y - own.y, dz = other.z - own.z;
            float strength = (7.0f - sqrtf(dx * dx + dy * dy + dz * dz)) / 7.0f;
            std::printf(" close=%s", ck_f(strength).c_str());
        }
        else if (op == "ru"|| op == "rupdate")
        {
            ck_cam->updateCameraRecoil(from_bits(w[1]));
        }
        else if (op == "setframe") { ck_cam->m_frameTime = from_bits(w[1]); }
        else if (op == "writeframe")
        {
            Vec3 p = ck_read_vec(w, 1);
            ck_cam->writeFrame(p, from_bits(w[4]));
        }
        else if (op == "readframe")
        {
            Vec3 p = ck_cam->readFrame();
            std::printf(" read=%s", ck_vec(p).c_str());
        }
        else if (op == "viewframe") { ck_cam->viewFrame(); }
        else if (op == "recording") { ck_cam->setRecordingValid(w[1] == "1"); }
        else if (op == "resetview") { ck_cam->resetCameraView(w[1] == "1"); }
        else if (op == "extern")
        {
            Mat4 m = ck_read_mat(w, 1);
            ck_cam->setExternCameraTrans(m);
        }
        else if (op == "shakefields")
        {
            ck_cam->m_soldierShakeX = from_bits(w[1]);
            ck_cam->m_soldierShakeY = from_bits(w[2]);
            ck_cam->m_closeVehicleCheckTime = from_bits(w[3]);
        }
        else if (op == "freefields")
        {
            // death camera inputs: direction xyz, wanted radius, target xyz
            ck_free->_dword250 = from_bits(w[1]); ck_free->_dword254 = from_bits(w[2]); ck_free->_float258 = from_bits(w[3]);
            ck_free->_float27C = from_bits(w[4]);
            ck_free->_vec270[0] = from_bits(w[5]); ck_free->_vec270[1] = from_bits(w[6]); ck_free->_vec270[2] = from_bits(w[7]);
        }
        else if (op == "freeview") { ck_free->m_viewMode = number(w[1]); }
        else if (op == "resettrace") { ck_free->resetTraceCamera(); }
        else if (op == "overfields")
        {
            ck_over->m_speedScale = from_bits(w[1]);
            ck_over->m_defaultTeam = number(w[2]);
        }
        else if (op == "overinput")
        {
            io::PlayerInput input;
            memset(&input, 0, sizeof input);
            const bool yb = w[3] == "1", tb = w[5] == "1";
            if (yb) input.mappingFlags |= (1ULL << io::PIYaw);
            input.inputs[io::PIYaw] = from_bits(w[2]);
            if (tb) input.mappingFlags |= (1ULL << io::PIThrottle);
            input.inputs[io::PIThrottle] = from_bits(w[4]);
            ck_over->handlePlayerInputDefault(0, input, from_bits(w[1]), 0);
        }
        else if (op == "overpan")
        {
            ck_over->pan(from_bits(w[1]), from_bits(w[2]), from_bits(w[3]));
        }
        else if (op == "springset")
        {
            CameraSpring& s = w[1] == "a" ? ck_spring_a : ck_spring_b;
            const string& f = w[2];
            if (f == "amplitude") s.amplitude = ck_read_vec(w, 3);
            else if (f == "zoom") s.zoomDamping = ck_read_vec(w, 3);
            else if (f == "stiff") s.stiffness = ck_read_vec(w, 3);
            else if (f == "move") s.move = ck_read_vec(w, 3);
            else if (f == "hit") s.hit = ck_read_vec(w, 3);
            else if (f == "fire") s.fire = ck_read_vec(w, 3);
            else if (f == "look") { s.look.x = from_bits(w[3]); s.look.y = from_bits(w[4]); }
        }
        else if (op == "springmerge")
        {
            ck_spring_a.merge(&ck_spring_b);
            std::printf(" spring=%s", ck_spring_show(ck_spring_a).c_str());
        }
        else if (op == "springshow")
        {
            const CameraSpring& s = w[1] == "a" ? ck_spring_a : ck_spring_b;
            std::printf(" spring=%s", ck_spring_show(s).c_str());
        }
        else if (op == "followid")
        {
            ck_free->m_followedPlayerId = number(w[1]);
        }
        else if (op == "springstep")
        {
            implicitEulerSpring(ck_spring_pos, ck_spring_vel, from_bits(w[1]), from_bits(w[2]), from_bits(w[3]),
                                from_bits(w[4]), from_bits(w[5]));
            std::printf(" springstep=%s,%s", ck_f(ck_spring_pos).c_str(), ck_f(ck_spring_vel).c_str());
        }
        else if (op == "slerp")
        {
            Quat a, b, q;
            a.x = from_bits(w[1]); a.y = from_bits(w[2]); a.z = from_bits(w[3]); a.w = from_bits(w[4]);
            b.x = from_bits(w[5]); b.y = from_bits(w[6]); b.z = from_bits(w[7]); b.w = from_bits(w[8]);
            q.slerp(a, b, from_bits(w[9]));
            std::printf(" slerp=%s,%s,%s,%s", ck_f(q.x).c_str(), ck_f(q.y).c_str(), ck_f(q.z).c_str(), ck_f(q.w).c_str());
        }
        if (op != "mode" && op != "trans" && op != "fov" && op != "readframe" && op != "springmerge" && op != "springshow" && op != "slerp" && op != "springstep" && op != "closestrength")
            ck_show();
        else
        {
            // The inline results were printed before this line's fields.
            ck_show();
        }
    }
    return argc != 2;
}
int main(int argc, char** argv) { return ck_main(argc, argv); }
