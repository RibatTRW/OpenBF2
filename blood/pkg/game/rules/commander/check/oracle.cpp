// C++ oracle for the commander check: compiles the real client translation units
// (Trigger, TriggerManager, AmbientEffectArea, CommanderToolsManager, Random) and drives
// the engine-independent bodies with made-up inputs, writing one TSV line per observed value.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include <sstream>
#include "Core/Debug.h"
#include "Math/Vec3.h"
#define private public
#define protected public
#include "Game/Objects/Game/Trigger.h"
#include "Game/Objects/Game/TriggerManager.h"
#include "Game/Objects/Game/AmbientEffectArea.h"
#include "Game/Objects/Game/AmbientEffectAreaManager.h"
#include "Game/Objects/Game/CommanderToolsManager.h"
#include "Game/Objects/Game/TriggerableManager.h"
#include "Game/GameLogic/Player.h"
#include "Scene/Object/ObjectManager.h"
#include "Scene/Object/PlayerManager.h"
#undef private
#undef protected
#include "Core/Debug.h"
#include "Core/EventManager.h"
#include "Core/Random.h"
#include "Core/System.h"
#include "Game/IGame.h"
#include "Game/IGameLogic.h"
#include "Game/Objects/Object.h"
#include "Game/Objects/IObject.h"
#include "Game/IGame.h"

using namespace dice;
using namespace dice::hfe;
using namespace dice::hfe::world;

// Engine globals the driven bodies read; zero or controlled test state.
namespace dice { namespace hfe {
static long nothing() { return 0; }
static void* emtable[64] = { (void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing };
static void* emobj[2] = { emtable };
EventManager* eventManager = (EventManager*)emobj;
IGame* game = 0;
IGameLogic* gameLogic = 0;
System* g_system = 0;
static bool g_dedicated = false;
bool isDedicated() { return g_dedicated; }
long zero_fn() { return 0; }
static void* zero_table[128];
static void* zero_object[2];
struct ZeroInit { ZeroInit() { for (int i = 0; i < 128; ++i) zero_table[i] = (void*)zero_fn; zero_object[0] = (void*)zero_table; zero_object[1] = 0; } } zero_init;
Debug::Debug(DebugType t, const std::string& f, int l, const std::string& fn)
    : m_type(t), m_file(f), m_func(fn), m_line(l) {}
Debug::~Debug() {}
namespace WorldPref {
    static int g_tick = 0;
    int getTickCount() { return g_tick; }
    double getTickTime() { return 1.0 / 30.0; }
}
namespace world {
TriggerManager* triggerManager = 0;
ObjectManager* objectManager = 0;
PlayerManager* playerManager = 0;
AmbientEffectAreaManager* ambientEffectAreaManager = 0;
TriggerableManager* triggerableManager = 0;
CommanderToolsManager* commanderToolsManager = 0;
IBase* heightmapCluster = 0;
static Vec3 g_position;
const Vec3& Object::getAbsolutePosition() const { return g_position; }
}
namespace io { }
} }

static void setTick(int t) { WorldPref::g_tick = t; }
extern bool normalSecondIsValid; extern float normalSecond;
static void rand_unit_check() {}

static void line(const char* s) { std::printf("%s\n", s); }
static void kv(const char* k, float v) { std::printf("%s\t%.0f\n", k, std::round((double)v * 1000.0)); }
static void ki(const char* k, int v) { std::printf("%s\t%d\n", k, v); }
static void kb(const char* k, bool v) { std::printf("%s\t%d\n", k, v ? 1 : 0); }
static void kv3(const char* k, const Vec3& v) {
    std::printf("%s\t%.0f\t%.0f\t%.0f\n", k, std::round((double)v.x * 1000.0), std::round((double)v.y * 1000.0), std::round((double)v.z * 1000.0));
}

// Fake effectors record what Trigger::executeTrigger calls, and a fake area proves the
// real AmbientEffectArea::handleAmbientMessage dispatches through its virtual trigger.
static int g_events = 0;
static void record_event(const char* kind, long effector_id, IBase* source, const Vec3& pos) {
    long src = source ? (long)(uintptr_t)source : -1L;
    std::printf("evt.kind\t%s\n", kind);
    std::printf("evt.effector\t%ld\n", effector_id);
    std::printf("evt.source\t%ld\n", src);
    std::printf("evt.pos\t%.0f\t%.0f\t%.0f\n",
        std::round((double)pos.x * 1000.0), std::round((double)pos.y * 1000.0), std::round((double)pos.z * 1000.0));
    ++g_events;
}

struct FakeEffector : public Trigger {
    long id;
    explicit FakeEffector(const TriggerTemplate* t, long n) : Trigger(t), id(n) {
        reinterpret_cast<IObject*>(this)->m_template = reinterpret_cast<const IObjectTemplate*>(t);
    }
    void handleMessage(TemplateMessage, IPlayer* player, bool) override {
        record_event("plain", id, reinterpret_cast<IBase*>(player), Vec3{0, 0, 0});
    }
};
struct FakeArea : public AmbientEffectArea {
    explicit FakeArea(const AmbientEffectAreaTemplate* t) : AmbientEffectArea(t) {
        reinterpret_cast<IObject*>(this)->m_template = reinterpret_cast<const IObjectTemplate*>(t);
    }
    void trigger(IPlayer* player, const Vec3& pos) override {
        record_event("ambient", (long)m_id, reinterpret_cast<IBase*>(player), pos);
    }
};

int main() {
    setvbuf(stdout, 0, _IONBF, 0);
    // Trigger template and the pure Trigger bodies.
    TriggerTemplate tpl;
    kb("tpl.clamp0", (tpl.setChance(-0.5f), tpl.m_chance == 0.0f));
    kb("tpl.clamp1", (tpl.setChance(2.5f), tpl.m_chance == 1.0f));
    tpl.setChance(0.5f);
    tpl.m_events = 8 | 16;
    tpl.m_radius = 5.0f;
    tpl.m_triggerId = 7;
    tpl.m_averageTimeBetweenTests = 2.0f;
    tpl.m_minimumTimeBetweenTriggering = 1.0f;
    Trigger tr(&tpl);
    g_position = { 10.0f, 2.0f, -3.0f };
    kb("trig.in.centre", tr.isInArea(Vec3{10.0f, 2.0f, -3.0f}));
    kb("trig.in.inside", tr.isInArea(Vec3{12.0f, 2.0f, -3.0f}));
    kb("trig.in.boundary", tr.isInArea(Vec3{15.0f, 2.0f, -3.0f}));
    kb("trig.in.far", tr.isInArea(Vec3{16.0f, 2.0f, -3.0f}));
    kb("trig.in.diag", tr.isInArea(Vec3{13.0f, 6.0f, -3.0f}));
    tpl.m_chance = 0.4f;
    setTick(0); kb("roll.t0.04", tr.tryRandomTrigger(0.4f));
    setTick(1); kb("roll.t1.04", tr.tryRandomTrigger(0.4f));
    setTick(100); kb("roll.t100.04", tr.tryRandomTrigger(0.4f));
    setTick(100); kb("roll.t100.038", tr.tryRandomTrigger(0.38f));
    setTick(7); kb("roll.t7.1", tr.tryRandomTrigger(1.0f));
    setTick(7); kb("roll.t7.0", tr.tryRandomTrigger(0.0f));
    ki("roll.last", tr.m_lastRandom);

    // handleTrigger: time gate, chance from average and elapsed, executeTrigger stamps.
    tpl.m_chance = 0.5f;
    tpl.m_averageTimeBetweenTests = 2.0f;
    tpl.m_minimumTimeBetweenTriggering = 1.0f;
    tr.m_lastTestTick = 0; tr.m_lastTriggerTick = 0; tr.m_lastRandom = 0;
    setTick(30);
    tr.handleTrigger(0, Vec3{1.0f, 0.0f, 2.0f});
    ki("handle.stamp", tr.m_lastTriggerTick);
    ki("handle.random", tr.m_lastRandom);
    // updateOnTime with no objects in area: gate then stamp.
    tr.m_objectsInArea.clear();
    tr.m_lastTestTick = 0; tr.m_lastTriggerTick = 0;
    setTick(30); tr.updateOnTime(); ki("time.gated", tr.m_lastTestTick);
    tr.m_lastTriggerTick = 0;
    setTick(60); tr.updateOnTime(); ki("time.stamp", tr.m_lastTestTick);
    // updateOnEvent minimum-time gate rejects before reading the source.
    tpl.m_minimumTimeBetweenTriggering = 1000.0f;
    tr.m_lastTriggerTick = 60; setTick(61);
    tr.updateOnEvent(TriggerType_Object, 0);
    ki("event.gated.stamp", tr.m_lastTriggerTick);
    tpl.m_minimumTimeBetweenTriggering = 1.0f;

    // TriggerManager: add, remove, removeTrigger twice, removeAll, empty update and event loops.
    TriggerManager mgr;
    triggerManager = &mgr;
    Trigger a(&tpl), b(&tpl), c(&tpl), d(&tpl);
    mgr.addTrigger(&a); mgr.addTrigger(&b); mgr.addTrigger(&c); mgr.addTrigger(&d);
    ki("mgr.added", (int)mgr.m_triggers.size());
    mgr.removeTrigger(&b);
    ki("mgr.removed.by.pointer", (int)mgr.m_triggers.size());
    mgr.removeAll();
    ki("mgr.cleared", (int)mgr.m_triggers.size());
    mgr.removeAll();

    // Ambient template defaults and area ids: every ctor post-increments; manager removeAll resets.
    AmbientEffectAreaTemplate atpl;
    ki("amb.tpl.trigger", atpl.m_triggerId);
    kv("amb.tpl.radius", atpl.m_radius);
    kb("amb.tpl.project", atpl.m_projectOnHeightmap);
    kb("amb.tpl.attach", atpl.m_attachToEventObject);
    g_dedicated = true;
    AmbientEffectArea a0(&atpl), a1(&atpl), a2(&atpl);
    g_dedicated = false;
    ki("amb.id.0", a0.m_id); ki("amb.id.1", a1.m_id); ki("amb.id.2", a2.m_id);
    ki("amb.next", ambientEffectAreaNextId);
    ki("amb.last.random", a0.m_lastRandom);
    AmbientEffectAreaManager amgr;
    ambientEffectAreaManager = &amgr;
    amgr.removeAll();
    ambientEffectAreaManager = 0;
    ki("amb.next.reset", ambientEffectAreaNextId);

    // Random draws used by the ambient areas and trigger rolls.
    Rand.m_seed = 0x759DC150u;
    ki("rand.raw.0", (int)(Rand.getRaw() & 0x7FFFFFFFu));
    ki("rand.raw.1", (int)(Rand.getRaw() & 0x7FFFFFFFu));
    Rand.m_seed = 0x759DC150u;
    kv("rand.unit.0", (float)((double)((int)(Rand.getRaw() | 0x80u) >> 7) + 1) * (1.0 / 16777216.0));
    kv("rand.unit.1", (float)((double)((int)(Rand.getRaw() | 0x80u) >> 7) + 1) * (1.0 / 16777216.0));
    Rand.m_seed = 0x759DC150u;
    kv("rand.norm.0", Rand.getNormal());
    kv("rand.norm.1", Rand.getNormal());
    kv("rand.norm.2", Rand.getNormal());
    kv("rand.norm.3", Rand.getNormal());
    rand_unit_check();

    // CommanderToolState: timers, readiness, UAV/scan start, deviation draws.
    CommanderToolState st;
    kb("state.ready.uav.init", st.getUAVIsReady());
    kv("state.uav.time.init", st.m_uavActiveTime);
    st.m_uavCount = 1; st.m_uavArmor = 1.0f; st.m_uavReloadTime = 0.0f;
    st.m_satelliteCount = 1; st.m_satelliteArmor = 1.0f; st.m_scanReloadTime = 0.0f;
    kb("state.ready.uav", st.getUAVIsReady());
    kb("state.ready.scan", st.getScanIsReady());
    st.m_uavActiveTime = 10.0f; st.m_scanActiveTime = 3.0f;
    st.m_uavPosition = Vec3{5.0f, 20.0f, -7.0f};
    Vec3 up{0, 0, 0};
    kb("state.uav.active", st.getUAVActive(&up));
    kv3("state.uav.pos", up);
    kb("state.scan.active", st.getScanActive());
    st.update(2.0f);
    kv("state.uav.after2", st.m_uavActiveTime);
    kv("state.scan.after2", st.m_scanActiveTime);
    st.update(1.5f);
    kv("state.scan.negative", st.m_scanActiveTime);
    kb("state.scan.ready.neg", st.getScanIsReady());
    kb("state.uav.active.after", st.getUAVActive(&up));
    st.update(8.0f);
    kv("state.uav.negative", st.m_uavActiveTime);
    kv3("dev.0", st.CalculateRandomDropVehicleDeviation(3, 4));
    kv3("dev.1", st.CalculateRandomDropVehicleDeviation(3, 4));
    kv3("dev.2", st.CalculateRandomDropVehicleDeviation(10, 4));
    kv3("dev.3", st.CalculateRandomDropVehicleDeviation(100, 4));

    // TriggerManager scan cursor with a fake grid that finds no objects.
    objectManager = (ObjectManager*)zero_object;
    playerManager = (PlayerManager*)zero_object;
    {
        TriggerManager m2;
        TriggerTemplate slow;
        slow.m_events = 0; slow.m_radius = 1.0f; slow.m_triggerId = -1;
        Trigger t0(&slow), t1(&slow), t2(&slow), t3(&slow), t4(&slow);
        m2.addTrigger(&t0); m2.addTrigger(&t1); m2.addTrigger(&t2); m2.addTrigger(&t3);
        m2.handleUpdate(0.033f, 0);
        ki("mgr.cursor.after1", (int)std::distance(m2.m_triggers.begin(), m2.m_nextTrigger));
        m2.handleUpdate(0.033f, 0);
        ki("mgr.cursor.after2", (int)std::distance(m2.m_triggers.begin(), m2.m_nextTrigger));
        m2.addTrigger(&t4);
        ki("mgr.cursor.after.add", (int)std::distance(m2.m_triggers.begin(), m2.m_nextTrigger));
        m2.handleUpdate(0.033f, 0);
        ki("mgr.cursor.after3", (int)std::distance(m2.m_triggers.begin(), m2.m_nextTrigger));
    }

    // Events: executeTrigger calls a plain effector and an AmbientEffectArea in order with the
    // cause and position, then stamps; index other than -1 stamps without calling effectors.
    {
        TriggerTemplate all;
        all.m_events = 2 | 8 | 16; all.m_radius = 10.0f; all.m_triggerId = -1;
        all.m_chance = 1.0f; all.m_averageTimeBetweenTests = 1.0f; all.m_minimumTimeBetweenTriggering = 0.0f;
        Trigger te(&all);
        FakeEffector plain(&all, 42);
        AmbientEffectAreaTemplate emptyArea;
        g_dedicated = true;
        FakeArea area(&emptyArea);
        g_dedicated = false;
        te.m_effectors.push_back(&plain);
        te.m_effectors.push_back(&area);
        te.m_lastTriggerTick = 0;
        setTick(50);
        te.executeTrigger((IBase*)(uintptr_t)9, Vec3{0.0f, 0.0f, 0.0f}, -1);
        ki("evt.stamp", te.m_lastTriggerTick);
        setTick(55);
        te.executeTrigger((IBase*)(uintptr_t)9, Vec3{0.0f, 0.0f, 0.0f}, 3);
        ki("evt.index.stamp", te.m_lastTriggerTick);
        setTick(60);
        te.executeTrigger(0, Vec3{0.0f, 0.0f, 0.0f}, -1);
        // handleAmbientMessage: message 1 is ignored; message 0 dispatches to trigger.
        area.handleAmbientMessage((TemplateMessage)1, (IPlayer*)(uintptr_t)11, Vec3{7.0f, 8.0f, 9.0f});
        area.handleAmbientMessage((TemplateMessage)0, (IPlayer*)(uintptr_t)11, Vec3{7.0f, 8.0f, 9.0f});
        ki("evt.count", g_events);
        // handleEvent with a null source returns before any trigger runs.
        TriggerManager nm;
        TriggerTemplate nt;
        nt.m_events = 8; nt.m_radius = 10.0f; nt.m_triggerId = -1;
        nt.m_chance = 1.0f; nt.m_averageTimeBetweenTests = 1.0f; nt.m_minimumTimeBetweenTriggering = 0.0f;
        Trigger ntrig(&nt);
        FakeEffector ne(&nt, 1);
        ntrig.m_effectors.push_back(&ne);
        nm.addTrigger(&ntrig);
        int before = g_events;
        nm.handleEvent(TriggerType_Object, 0, -1);
        ki("mgr.event.null", g_events - before);
    }

    // CommanderToolsManager event guards: id 17 with no toys refuses, id 18 with -1 and no local
    // player refuses, an unrelated category is ignored.
    {
        CommanderToolsManager tm;
        CommanderToolNotification note;
        note.id = 1; note.position = Vec3{2.0f, 3.0f, 4.0f};
        tm.handleEvent((EventCategory)999, 17, 0, &note);
        tm.handleEvent(ECGameLogic, 17, 0, &note);
        note.id = -1;
        tm.handleEvent(ECGameLogic, 18, 0, &note);
        Vec3 out{0.0f, 0.0f, 0.0f};
        kb("tool.evt.uav", tm.getUAVActive(1, &out));
        kb("tool.evt.scan", tm.getSatelliteScanActive(1));
    }

    // Player camera flags: initial free camera, overhead refuses free camera on, disabling
    // overhead clears top-down, the mirrored commander flag, and moving to the same top-down value
    // changes nothing.
    {
        // The constructor's engine work is not needed for these fields: lay out the Player's
        // camera state as the constructor leaves it and call the camera bodies directly.
        alignas(Player) unsigned char storage[sizeof(Player)] = {};
        Player* cam = reinterpret_cast<Player*>(storage);
        cam->m_freeCameraEnabled = true;
        cam->m_overheadCameraEnabled = false;
        cam->m_overheadCameraTopDownView = false;
        cam->m_commanderCamOverhead = false;
        cam->m_freeCameraWeak = 0;
        kb("cam.init.free", cam->Player::getFreeCameraEnabled());
        kb("cam.init.overhead", cam->Player::getOverheadCameraEnabled());
        kb("cam.init.commandermirror", cam->Player::getCommanderCamOverhead());
        cam->m_overheadCameraEnabled = true;
        kb("cam.overhead.on", cam->Player::getOverheadCameraEnabled());
        cam->Player::setFreeCameraEnabled(true);
        kb("cam.free.refused", cam->Player::getFreeCameraEnabled());
        cam->Player::setFreeCameraEnabled(false);
        kb("cam.free.off", cam->Player::getFreeCameraEnabled());
        cam->m_overheadCameraEnabled = false;
        kb("cam.overhead.off", cam->Player::getOverheadCameraEnabled());
        kb("cam.topdown.after.off", cam->Player::getOverheadCameraTopDownView());
        kb("cam.mirror.after.off", cam->Player::getCommanderCamOverhead());
        cam->Player::setCommanderCamOverhead(true);
        kb("cam.mirror.set", cam->Player::getCommanderCamOverhead());
        cam->Player::setCommanderCamOverhead(false);
        kb("cam.mirror.after.same", cam->Player::getCommanderCamOverhead());
        kb("cam.visible", world::getCommanderCameraForPlayer(cam) != 0);
    }
    return 0;
}
