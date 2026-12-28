// C++ oracle for the commander check: compiles the real client translation units
// (Trigger, TriggerManager, AmbientEffectArea, CommanderToolsManager, Random) and drives
// the engine-independent bodies with made-up inputs, writing one TSV line per observed value.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "Math/Vec3.h"
#define private public
#define protected public
#include "Game/Objects/Game/Trigger.h"
#include "Game/Objects/Game/TriggerManager.h"
#include "Game/Objects/Game/AmbientEffectArea.h"
#include "Game/Objects/Game/AmbientEffectAreaManager.h"
#include "Game/Objects/Game/CommanderToolsManager.h"
#include "Game/Objects/Game/TriggerableManager.h"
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
bool isDedicated() { return true; }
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
    mgr.handleUpdate(0.033f, 0);
    ki("mgr.update.empty", (int)mgr.m_triggers.size());
    mgr.handleEvent(TriggerType_Object, 0, -1);
    ki("mgr.event.null", (int)mgr.m_triggers.size());
    mgr.removeAll();

    // Ambient template defaults and area ids: every ctor post-increments; manager removeAll resets.
    AmbientEffectAreaTemplate atpl;
    ki("amb.tpl.trigger", atpl.m_triggerId);
    kv("amb.tpl.radius", atpl.m_radius);
    kb("amb.tpl.project", atpl.m_projectOnHeightmap);
    kb("amb.tpl.attach", atpl.m_attachToEventObject);
    AmbientEffectArea a0(&atpl), a1(&atpl), a2(&atpl);
    ki("amb.id.0", a0.m_id); ki("amb.id.1", a1.m_id); ki("amb.id.2", a2.m_id);
    ki("amb.next", ambientEffectAreaNextId);
    ki("amb.last.random", a0.m_lastRandom);
    AmbientEffectAreaManager amgr;
    ambientEffectAreaManager = &amgr;
    amgr.removeAll();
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
    return 0;
}
