// Plays a script of calls on the game's own deviation, recoil, zoom, animation and target components and
// prints every field after each call. checks/programs/check_g2 plays the same script in Blood and must print
// the same.
//
// Usage: g2 <script>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "Core/Ids.h"
#include "Game/IGameLogic.h"
#include "Core/System.h"
#include "Core/Random.h"
#include "IO/Input/Input.h"
#include "Game/Objects/Base/SimpleObjectTemplate.h"
#include "Game/Objects/GenericFireArmTemplate.h"
#include "Game/Objects/Weapons/GenericFireArm.h"
#include "Game/Objects/CompTemplateBases.h"
#include "Game/Objects/Weapons/DeviationComponents/DeviationComp.h"
#include "Game/Objects/Weapons/DeviationComponents/SimpleDeviationComp.h"
#include "Game/Objects/Weapons/DeviationComponents/SoldierDeviationComp.h"
#include "Game/Objects/Weapons/DeviationComponents/TargetDeviationComp.h"
#include "Game/Objects/Weapons/RecoilComponents/WeaponBasedRecoilComp.h"
#include "Game/Objects/Weapons/RecoilComponents/SoldierBasedRecoilComp.h"
#include "Game/Objects/Weapons/ZoomComponents/DefaultZoomComp.h"
#include "Game/Objects/Weapons/ZoomComponents/ToggleCameraComp.h"
#include "Game/Objects/Weapons/AnimationComponents/DefaultAnimationComp.h"
#include "Game/Objects/Weapons/AnimationComponents/ThrownAnimationComp.h"
#include "Game/Objects/Weapons/TargetComponents/SimpleTargetComp.h"
#include "Game/Objects/Weapons/TargetComponents/MultiFireArmTargetComp.h"
#include "Game/Objects/Weapons/TargetComponents/LPTargetComp.h"
using namespace dice::hfe;
using namespace dice::hfe::world;

namespace {
std::vector<std::string> split(const std::string& line)
{
    std::vector<std::string> f;
    std::istringstream in(line);
    std::string w;
    while (in >> w) f.push_back(w);
    if (f.empty()) f.push_back("");
    return f;
}
std::string bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return std::to_string(u); }
std::string b(bool x) { return x ? "1" : "0"; }
std::string it(long long x) { return std::to_string(x); }
float F(const std::string& s) { return std::strtof(s.c_str(), 0); }
int I(const std::string& s) { return int(std::strtol(s.c_str(), 0, 10)); }
bool B(const std::string& s) { return I(s) != 0; }
std::string vecBits(const std::vector<float>& v)
{
    std::string out = it(v.size());
    for (float x : v) out += " " + bits(x);
    return out;
}

static long g2_false() { return 0; }
static void* g2_logic_table[256];
static void* g2_logic_obj[1];
struct BaseState { };
GenericFireArm* arm = 0;

struct DevTpl { int kind; DeviationCompTemplate* b; SimpleDeviationCompTemplate* si; SoldierDeviationCompTemplate* so; TargetDeviationCompTemplate* t; };
struct RecTpl { int kind; WeaponBasedRecoilCompTemplate* w; SoldierBasedRecoilCompTemplate* s; };
struct ZoomTpl { int kind; DefaultZoomCompTemplate* d; ToggleCameraCompTemplate* t; };
struct AnimTpl { int kind; DefaultAnimationCompTemplate* d; ThrownAnimationCompTemplate* t; };
struct TargTpl { int kind; TargetCompTemplate* b; SimpleTargetCompTemplate* si; MultiFireArmTargetCompTemplate* mu; LPTargetCompTemplate* lp; };

struct DComp { int kind; unsigned long long tpl; DeviationComp* b; SimpleDeviationComp* si; SoldierDeviationComp* so; TargetDeviationComp* t; };
struct RComp { int kind; unsigned long long tpl; RecoilComp* b; WeaponBasedRecoilComp* w; SoldierBasedRecoilComp* s; };
struct ZComp { int kind; unsigned long long tpl; ZoomComp* b; DefaultZoomComp* d; ToggleCameraComp* t; };
struct AComp { int kind; unsigned long long tpl; AnimationComp* b; DefaultAnimationComp* d; ThrownAnimationComp* t; };
struct TComp { int kind; unsigned long long tpl; TargetComp* b; SimpleTargetComp* si; MultiFireArmTargetComp* mu; LPTargetComp* lp; };

std::vector<DevTpl> devT; std::vector<RecTpl> recT; std::vector<ZoomTpl> zoomT; std::vector<AnimTpl> animT; std::vector<TargTpl> targT;
std::vector<DComp> devC; std::vector<RComp> recC; std::vector<ZComp> zoomC; std::vector<AComp> animC; std::vector<TComp> targC;

std::string devKind(int k) { return k == 0 ? "D" : k == 1 ? "Si" : k == 2 ? "So" : "T"; }
std::string devShow()
{
    std::string out;
    for (size_t i = 0; i < devT.size(); ++i)
    {
        const DevTpl& t = devT[i];
        out += " T" + it(i) + ":k" + devKind(t.kind) + " " + bits(t.b->getFireDevAdd()) + " " + bits(t.b->getFireDevSub()) + " "
             + bits(t.b->getFireDevMax()) + " " + bits(t.b->getMinDev()) + " " + bits(t.b->getSubProjectileDev());
        if (t.kind == 2)
            out += " " + bits(t.so->getTurnDevAddPitch()) + " " + bits(t.so->getTurnDevAddYaw()) + " " + bits(t.so->getTurnDevSub()) + " "
                 + bits(t.so->getTurnDevMax()) + " " + bits(t.so->getSpeedDevAddForward()) + " " + bits(t.so->getSpeedDevAddStrafe()) + " "
                 + bits(t.so->getSpeedDevSub()) + " " + bits(t.so->getSpeedDevMax()) + " " + bits(t.so->getMiscDevAddJump()) + " "
                 + bits(t.so->getMiscDevSub()) + " " + bits(t.so->getMiscDevMax()) + " " + bits(t.so->getDevModStand()) + " "
                 + bits(t.so->getDevModCrouch()) + " " + bits(t.so->getDevModLie()) + " " + bits(t.so->getDevModZoom());
        else if (t.kind == 3)
            out += " " + bits(t.t->getRadius());
    }
    for (size_t c = 0; c < devC.size(); ++c)
    {
        const DComp& d = devC[c];
        out += " C" + it(c) + ":k" + devKind(d.kind) + " t" + it(d.tpl);
        if (d.kind == 1)
            out += " " + bits(d.b->m_deviation) + " " + bits(d.b->m_fireDeviation) + " " + bits(d.b->m_cachedDeviationX) + " "
                 + bits(d.b->m_cachedDeviationY) + " " + bits(d.si->m_aiDeviation);
        else if (d.kind == 2)
            out += " " + bits(d.b->m_deviation) + " " + bits(d.b->m_fireDeviation) + " " + bits(d.b->m_cachedDeviationX) + " "
                 + bits(d.b->m_cachedDeviationY) + " " + bits(d.so->m_turnDeviation) + " " + bits(d.so->m_speedDeviation) + " "
                 + bits(d.so->m_miscDeviation) + " " + bits(d.so->m_poseModifier) + " " + bits(d.so->m_zoomModifier) + " "
                 + b(d.so->m_zoomed) + " " + bits(d.so->m_aiDeviation);
        else
        {
            out += " " + bits(d.b->m_deviation) + " " + bits(d.b->m_fireDeviation) + " " + bits(d.b->m_cachedDeviationX) + " "
                 + bits(d.b->m_cachedDeviationY) + " " + bits(d.t->m_aiDeviation);
            out += " L" + it(d.t->m_fixedDeviations.size());
            for (int seq = 0; seq < 16; ++seq)
            {
                auto found = d.t->m_fixedDeviations.find(seq);
                if (found != d.t->m_fixedDeviations.end())
                    out += " " + it(found->first) + " " + bits(found->second.x) + " " + bits(found->second.y) + " " + bits(found->second.z);
            }
        }
    }
    return out;
}

std::string recDist(const RandomDistribution& d)
{
    int k = int(d.distribution);
    return "d" + it(k) + ",v" + bits(d.value) + ",var" + bits(d.variation) + ",rel" + b(d.relative);
}
std::string recShow()
{
    std::string out;
    for (size_t i = 0; i < recT.size(); ++i)
    {
        const RecTpl& t = recT[i];
        out += " T" + it(i) + ":k" + (t.kind == 0 ? "W" : "S");
        if (t.kind == 0)
            out += " " + bits(t.w->getRecoilForce()) + " " + bits(t.w->getRecoilSpeed()) + " " + bits(t.w->getRecoilSpeedGB()) + " "
                 + bits(t.w->getRecoilSize()) + " " + bits(t.w->getRecoilSpeedPeriod()) + " " + bits(t.w->getRecoilSpeedGBPeriod()) + " "
                 + bits(t.w->getCameraRecoilSpeed()) + " " + bits(t.w->getCameraRecoilSize());
        else
            out += " " + recDist(t.s->getRecoilForceUp()) + " " + recDist(t.s->getRecoilForceLeftRight()) + " " + b(t.s->getHasRecoilForce())
                 + " " + b(t.s->getGoBackOnRecoil()) + " " + bits(t.s->getZoomModifier()) + " " + it(t.s->getRecoilGraphFrameCount()) + " "
                 + bits(t.s->getRecoilGraphExponent()) + " " + bits(t.s->getRecoilGraphTotalMovement()) + " " + vecBits(t.s->getRecoilGraph())
                 + " " + vecBits(t.s->getRecoilGraphGoBack());
    }
    for (size_t c = 0; c < recC.size(); ++c)
    {
        const RComp& r = recC[c];
        out += " C" + it(c) + ":k" + (r.kind == 0 ? "W" : "S") + " t" + it(r.tpl);
        if (r.kind == 0)
            out += " " + bits(r.w->m_savedRelativePosition.x) + " " + bits(r.w->m_savedRelativePosition.y) + " " + bits(r.w->m_savedRelativePosition.z)
                 + " " + it(r.w->m_recoilEndTick) + " " + it(r.w->m_returnEndTick);
        else
        {
            out += " " + it(r.s->m_currentRecoilIndex) + " " + b(r.s->m_zoomed) + " " + bits(r.s->m_pitchRecoil) + " " + bits(r.s->m_yawRecoil);
            for (int i = 0; i < 10; ++i) out += " " + it(r.s->m_recoilTicks[i]);
        }
    }
    return out;
}

std::string zoomShow()
{
    std::string out;
    for (size_t i = 0; i < zoomT.size(); ++i)
    {
        const ZoomTpl& t = zoomT[i];
        out += " T" + it(i) + ":k" + (t.kind == 0 ? "D" : "T");
        if (t.kind == 0)
        {
            out += " " + it(int(t.d->getCameraInput())) + " " + b(t.d->getOnlyZoomWhenProne());
            out += " " + vecBits(t.d->getZoomFactors()) + " " + bits(t.d->getZoomDelay()) + " " + it(t.d->getZoomDelayInTicks()) + " "
                 + it(t.d->getZoomLod()) + " " + b(t.d->getZoomOutAfterFire()) + " " + bits(t.d->getChangeFovDelay()) + " "
                 + it(t.d->getChangeFovDelayInTicks()) + " " + bits(t.d->getMouseSpeedMod()) + " " + b(t.d->getDisableMuzzleWhenZoomed());
        }
        else
            out += " " + it(int(t.t->getCameraInput())) + " " + b(t.t->getOnlyZoomWhenProne()) + " " + it(t.t->getChangeCameraId()) + " "
                 + it(t.t->getChangeCameraViewMode()) + " " + it(t.t->getStartCameraId()) + " " + it(t.t->getStartCameraViewMode()) + " "
                 + b(t.t->getUseProjectileCamera()) + " " + b(t.t->getAllowUntoggledFire());
    }
    for (size_t c = 0; c < zoomC.size(); ++c)
    {
        const ZComp& z = zoomC[c];
        out += " C" + it(c) + ":k" + (z.kind == 0 ? "D" : "T") + " t" + it(z.tpl);
        if (z.kind == 0)
            out += " " + it(z.d->m_currentZoom) + " " + it(z.d->m_changeTick) + " " + b(z.d->m_pendingZoomLod) + " " + b(z.d->m_signalToggle) + " "
                 + b(z.d->m_pendingFov) + " " + it(z.d->m_dword28) + " " + b(z.d->m_waitingForBusy);
        else
            out += " " + it(z.t->m_prevCameraId) + " " + b(z.t->m_projectile.get() != 0);
    }
    return out;
}

std::string animShow()
{
    std::string out;
    for (size_t i = 0; i < animT.size(); ++i)
    {
        const AnimTpl& t = animT[i];
        out += " T" + it(i) + ":k" + (t.kind == 0 ? "D" : "T") + " " + b(t.kind == 0 ? t.d->getAnimateOnZoom() : t.t->getAnimateOnZoom());
        if (t.kind == 0)
            out += " " + b(t.d->getUseShiftAnimation()) + " " + bits(t.d->getShiftDelay()) + " " + it(t.d->getShiftDelayInTicks()) + " "
                 + b(t.d->getLoopingFire());
    }
    for (size_t c = 0; c < animC.size(); ++c)
    {
        const AComp& a = animC[c];
        out += " C" + it(c) + ":k" + (a.kind == 0 ? "D" : "T") + " t" + it(a.tpl);
        if (a.kind == 0)
            out += " " + b(a.d->m_activeAnimationSystem != 0) + " " + b(a.d->m_shiftPending) + " " + it(a.d->m_shiftDelayStartedAtTick) + " "
                 + b(a.d->m_signalDelayShiftStarted) + " " + it(a.d->m_ammoLeft);
        else
            out += " " + b(a.t->m_activeAnimationSystem != 0) + " " + b(a.t->m_throwStarted);
    }
    return out;
}

std::string optInt(const int* v) { return v ? it(*v) : "-"; }

std::string targShow()
{
    std::string out;
    for (size_t i = 0; i < targT.size(); ++i)
    {
        const TargTpl& t = targT[i];
        TargetCompTemplate* base = t.b;
        std::string kind = t.kind == 0 ? "T" : t.kind == 1 ? "Si" : t.kind == 2 ? "M" : "L";
        out += " T" + it(i) + ":k" + kind + " " + it(int(base->getTargetInput())) + " "
             + base->getOnLockChangeToWeaponName() + " " + b(base->getOnLockChangeToWeapon()) + " " + b(base->getSendVehicleLockWarning()) + " "
             + base->getConnectionEffect() + " " + b(base->getConnectionEffectOnlyWhenZoomed()) + " " + bits(base->getMaxDistance()) + " "
             + b(base->getSetTargetAtMaxDistance()) + " " + b(base->getUseCameraDirectionToTarget()) + " " + it(int(base->getTargetSystem()));
        if (t.kind == 1)
            out += " " + b(t.si->getUseDynamicVelocity()) + " " + bits(t.si->getMinVelocity()) + " " + bits(t.si->getMaxVelocity()) + " "
                 + bits(t.si->getVelocityModifier());
        else if (t.kind == 2)
            out += " " + bits(t.mu->getLockAngle()) + " " + bits(t.mu->getLockDelay()) + " " + it(t.mu->getLockDelayTicks()) + " "
                 + bits(t.mu->getLoseLockDelay()) + " " + it(t.mu->getLoseLockDelayTicks());
        else
            out += " " + t.lp->getTargetObjectTemplateName() + " " + bits(t.lp->getUpdateInterval()) + " " + it(t.lp->getUpdateIntervalTicks()) + " "
                 + b(t.lp->getDisableFireWhenActiveMissile()) + " " + b(t.lp->getDisableGuidanceOnReload());
    }
    for (size_t c = 0; c < targC.size(); ++c)
    {
        const TComp& tc = targC[c];
        TargetComp* t = tc.b;
        std::string kind = tc.kind == 0 ? "T" : tc.kind == 1 ? "Si" : tc.kind == 2 ? "M" : "L";
        out += " C" + it(c) + ":k" + kind + " t" + it(tc.tpl);
        std::string common = " " + bits(t->m_targetPoint.x) + " " + bits(t->m_targetPoint.y) + " " + bits(t->m_targetPoint.z) + " "
                           + b(t->m_onLockWeapon != 0) + " " + it(t->m_onLockWeaponLastTick) + " "
                           + (t->m_targetObject.get() ? "0" : "-") + " " + b(t->m_targetLock) + " "
                           + (t->m_lockVehicle.get() ? "0" : "-") + " " + b(t->m_reloadLatch) + " " + b(t->m_signalChangeTarget) + " "
                           + it(t->m_dword3C) + " " + b(t->m_connectionEffect != 0) + " " + b(t->m_zoomed) + " " + b(t->m_allowTargetSeek);
        out += common;
        if (tc.kind == 1)
            out += " " + std::string(tc.si->m_targetObject.get() ? "0" : "-");
        else if (tc.kind == 2)
            out += " " + b(tc.mu->m_acquiredFeedbackPending) + " " + b(tc.mu->m_losingLock) + " " + it(tc.mu->m_transitionTick) + " "
                 + it(tc.mu->m_targetChangeTick);
        else if (tc.kind == 3)
            out += " " + it(tc.lp->m_lastUpdateTick) + " " + (tc.lp->m_currentProjectile.get() ? "0" : "-") + " "
                 + (tc.lp->m_ownedTarget ? "0" : "-");
    }
    return out;
}

void resetAll()
{
    devT.clear(); recT.clear(); zoomT.clear(); animT.clear(); targT.clear();
    devC.clear(); recC.clear(); zoomC.clear(); animC.clear(); targC.clear();
    WorldPref::resetTickCount(0);
}

bool setDevProp(DevTpl& t, const std::vector<std::string>& f)
{
    const std::string& p = f[3];
    DeviationCompTemplate* b = t.b;
    bool fire = t.kind == 1 || t.kind == 2;
    if (p == "deviation.firedevadd" && fire) b->setFireDevAdd(F(f[4]));
    else if (p == "deviation.firedevsub" && fire) b->setFireDevSub(F(f[4]));
    else if (p == "deviation.firedevmax" && fire) b->setFireDevMax(F(f[4]));
    else if (p == "deviation.mindev") b->setMinDev(F(f[4]));
    else if (p == "deviation.subprojectiledev") b->setSubProjectileDev(F(f[4]));
    else if (p == "deviation.setfiredev") b->setFireDev(F(f[4]), F(f[5]), F(f[6]));
    else if (p == "deviation.setturndev" && t.kind == 2) t.so->setTurnDev(F(f[4]), F(f[5]), F(f[6]), F(f[7]));
    else if (p == "deviation.setspeeddev" && t.kind == 2) t.so->setSpeedDev(F(f[4]), F(f[5]), F(f[6]), F(f[7]));
    else if (p == "deviation.setmiscdev" && t.kind == 2) t.so->setMiscDev(F(f[4]), F(f[5]), F(f[6]));
    else if (p == "deviation.turndevaddpitch" && t.kind == 2) t.so->setTurnDevAddPitch(F(f[4]));
    else if (p == "deviation.turndevaddyaw" && t.kind == 2) t.so->setTurnDevAddYaw(F(f[4]));
    else if (p == "deviation.turndevsub" && t.kind == 2) t.so->setTurnDevSub(F(f[4]));
    else if (p == "deviation.turndevmax" && t.kind == 2) t.so->setTurnDevMax(F(f[4]));
    else if (p == "deviation.speeddevaddforward" && t.kind == 2) t.so->setSpeedDevAddForward(F(f[4]));
    else if (p == "deviation.speeddevaddstrafe" && t.kind == 2) t.so->setSpeedDevAddStrafe(F(f[4]));
    else if (p == "deviation.speeddevsub" && t.kind == 2) t.so->setSpeedDevSub(F(f[4]));
    else if (p == "deviation.speeddevmax" && t.kind == 2) t.so->setSpeedDevMax(F(f[4]));
    else if (p == "deviation.miscdevaddjump" && t.kind == 2) t.so->setMiscDevAddJump(F(f[4]));
    else if (p == "deviation.miscdevsub" && t.kind == 2) t.so->setMiscDevSub(F(f[4]));
    else if (p == "deviation.miscdevmax" && t.kind == 2) t.so->setMiscDevMax(F(f[4]));
    else if (p == "deviation.devmodstand" && t.kind == 2) t.so->setDevModStand(F(f[4]));
    else if (p == "deviation.devmodcrouch" && t.kind == 2) t.so->setDevModCrouch(F(f[4]));
    else if (p == "deviation.devmodlie" && t.kind == 2) t.so->setDevModLie(F(f[4]));
    else if (p == "deviation.devmodzoom" && t.kind == 2) t.so->setDevModZoom(F(f[4]));
    else if (p == "deviation.radius" && t.kind == 3) t.t->setRadius(F(f[4]));
    else return false;
    return true;
}

RandomDistribution parseDist(const std::string& token)
{
    RandomDistribution d;
    std::istringstream in(token);
    in >> d;
    return d;
}

bool setRecProp(RecTpl& t, const std::vector<std::string>& f)
{
    const std::string& p = f[3];
    if (t.kind == 0)
    {
        if (p == "recoil.recoilsize") t.w->setRecoilSize(F(f[4]));
        else if (p == "recoil.recoilspeed") t.w->setRecoilSpeed(F(f[4]));
        else if (p == "recoil.recoilspeedgb") t.w->setRecoilSpeedGB(F(f[4]));
        else if (p == "recoil.recoilforce") t.w->setRecoilForce(F(f[4]));
        else if (p == "recoil.camerarecoilspeed") t.w->setCameraRecoilSpeed(F(f[4]));
        else if (p == "recoil.camerarecoilsize") t.w->setCameraRecoilSize(F(f[4]));
        else return false;
        return true;
    }
    if (p == "recoil.hasrecoilforce") t.s->setHasRecoilForce(B(f[4]));
    else if (p == "recoil.gobackonrecoil") t.s->setGoBackOnRecoil(B(f[4]));
    else if (p == "recoil.recoilforceup") t.s->setRecoilForceUp(parseDist(f[4]));
    else if (p == "recoil.recoilforceleftright") t.s->setRecoilForceLeftRight(parseDist(f[4]));
    else if (p == "recoil.zoommodifier") t.s->setZoomModifier(F(f[4]));
    else if (p == "recoil.recoilgraphframecount") t.s->setRecoilGraphNumFrames(I(f[4]));
    else if (p == "recoil.recoilgraphexponent") t.s->setRecoilGraphExponent(F(f[4]));
    else if (p == "recoil.recoilgraphtotalmovement") t.s->setRecoilGraphTotalMove(F(f[4]));
    else return false;
    return true;
}

bool setZoomProp(ZoomTpl& t, const std::vector<std::string>& f)
{
    const std::string& p = f[3];
    if (p == "zoom.zoominput")
    {
        io::PlayerInputMap v = io::PINone;
        std::istringstream in(f[4]);
        in >> v;
        if (t.kind == 0) t.d->setCameraInput(v); else t.t->setCameraInput(v);
        return true;
    }
    if (p == "zoom.onlyzoomwhenprone") { if (t.kind == 0) t.d->setOnlyZoomWhenProne(B(f[4])); else t.t->setOnlyZoomWhenProne(B(f[4])); return true; }
    if (t.kind == 0)
    {
        if (p == "zoom.addzoomfactor") t.d->addZoomFactor(F(f[4]));
        else if (p == "zoom.zoomdelay") t.d->setZoomDelay(F(f[4]));
        else if (p == "zoom.changefovdelay") t.d->setChangeFovDelay(F(f[4]));
        else if (p == "zoom.zoomlod") t.d->setZoomLod(I(f[4]));
        else if (p == "zoom.zoomoutafterfire") t.d->setZoomOutAfterFire(B(f[4]));
        else if (p == "zoom.mousespeedmod") t.d->setMouseSpeedMod(F(f[4]));
        else if (p == "zoom.disablemuzzlewhenzoomed") t.d->setDisableMuzzleWhenZoomed(B(f[4]));
        else return false;
        return true;
    }
    if (p == "zoom.changecameraid") t.t->setChangeCameraId(I(f[4]));
    else if (p == "zoom.changecameraviewmode") t.t->setChangeCameraViewMode(I(f[4]));
    else if (p == "zoom.startcameraid") t.t->setStartCameraId(I(f[4]));
    else if (p == "zoom.startcameraviewmode") t.t->setStartCameraViewMode(I(f[4]));
    else if (p == "zoom.useprojectilecamera") t.t->setUseProjectileCamera(B(f[4]));
    else if (p == "zoom.allowuntoggledfire") t.t->setAllowUntoggledFire(B(f[4]));
    else return false;
    return true;
}

bool setAnimProp(AnimTpl& t, const std::vector<std::string>& f)
{
    const std::string& p = f[3];
    if (p == "animation.animateonzoom") { if (t.kind != 0) return false; t.d->setAnimateOnZoom(B(f[4])); return true; }
    if (t.kind == 0)
    {
        if (p == "animation.useshiftanimation") t.d->setUseShiftAnimation(B(f[4]));
        else if (p == "animation.shiftdelay") t.d->setShiftDelay(F(f[4]));
        else if (p == "animation.loopingfire") t.d->setLoopingFire(F(f[4]) != 0.0f);
        else return false;
        return true;
    }
    return false;
}

bool setTargProp(TargTpl& t, const std::vector<std::string>& f)
{
    const std::string& p = f[3];
    TargetCompTemplate* b = t.b;
    if (p == "target.targetinput")
    {
        io::PlayerInputMap v = io::PINone;
        std::istringstream in(f[4]);
        in >> v;
        b->setTargetInput(v);
        return true;
    }
    if (p == "target.targetsystem")
    {
        TargetSystem v = b->getTargetSystem();
        std::istringstream in(f[4]);
        in >> v;
        b->setTargetSystem(v);
        return true;
    }
    if (p == "target.maxdistance") b->setMaxDistance(F(f[4]));
    else if (p == "target.settargetatmaxdistance") b->setSetTargetAtMaxDistance(B(f[4]));
    else if (p == "target.onlockchangetoweapon") b->setOnLockChangeToWeapon(B(f[4]), f.size() > 5 ? f[5] : "");
    else if (p == "target.connectioneffect") b->setConnectionEffect(f.size() > 4 ? f[4] : "");
    else if (p == "target.connectioneffectonlywhenzoomed") b->setConnectionEffectOnlyWhenZoomed(true);
    else if (p == "target.usecameradirectiontotarget") b->setUseCameraDirectionToTarget(true);
    else if (p == "target.sendvehiclelockwarning") b->setSendVehicleLockWarning(true);
    else if (p == "target.usedynamicvelocity" && t.kind == 1) t.si->setUseDynamicVelocity(B(f[4]));
    else if (p == "target.minvelocity" && t.kind == 1) t.si->setMinVelocity(F(f[4]));
    else if (p == "target.maxvelocity" && t.kind == 1) t.si->setMaxVelocity(F(f[4]));
    else if (p == "target.velocitymodifier" && t.kind == 1) t.si->setVelocityModifier(F(f[4]));
    else if (p == "target.lockangle" && t.kind == 2) t.mu->setLockAngle(F(f[4]));
    else if (p == "target.lockdelay" && t.kind == 2) t.mu->setLockDelay(F(f[4]));
    else if (p == "target.loselockdelay" && t.kind == 2) t.mu->setLoseLockDelay(F(f[4]));
    else if (p == "target.targetobjecttemplate" && t.kind == 3) t.lp->setTargetObjectTemplate(f.size() > 4 ? f[4] : "");
    else if (p == "target.updateinterval" && t.kind == 3) t.lp->setUpdateInterval(F(f[4]));
    else if (p == "target.disablefirewhenactivemissile" && t.kind == 3) t.lp->setDisableFireWhenActiveMissile(B(f[4]));
    else if (p == "target.disableguidanceonreload" && t.kind == 3) t.lp->setDisableGuidanceOnReload(B(f[4]));
    else return false;
    return true;
}
}

long nothing() { return 0; }
int main(int, char** argv)
{
    static void* table[256]; for (void*& t : table) t = reinterpret_cast<void*>(&nothing);
    static void* manager[1024]; manager[0] = table;
    Object::mObjectManager = reinterpret_cast<ObjectManager*>(manager);
    for (void*& t : g2_logic_table) t = reinterpret_cast<void*>(&g2_false);
    g2_logic_obj[0] = g2_logic_table;
    ::dice::hfe::gameLogic = reinterpret_cast<::dice::hfe::IGameLogic*>(g2_logic_obj);
    {
        GenericFireArmTemplate* kind = new GenericFireArmTemplate();
        kind->setName("gun");
        arm = new GenericFireArm(kind);
    }
    std::ifstream script(argv[1]);
    std::string line;
    while (std::getline(script, line))
    {
        std::vector<std::string> f = split(line);
        const std::string& op = f[0];
        if (op.empty()) continue;
        if (op == "new") { resetAll(); continue; }
        if (op == "tick") { WorldPref::resetTickCount(unsigned(I(f[1]))); continue; }
        if (op == "dev")
        {
            const std::string& sub = f[1];
            if (sub == "tpl")
            {
                int k = I(f[2]);
                DevTpl t = { k, 0, 0, 0, 0 };
                if (k == 1) { t.si = new SimpleDeviationCompTemplate(); t.b = t.si; }
                else if (k == 2) { t.so = new SoldierDeviationCompTemplate(); t.b = t.so; }
                else { t.t = new TargetDeviationCompTemplate(); t.b = t.t; }
                devT.push_back(t);
            }
            else if (sub == "set")
            {
                bool ok = setDevProp(devT[size_t(I(f[2]))], f);
                std::printf("%s|%s\n", ok ? "1" : "0", devShow().c_str());
            }
            else if (sub == "new")
            {
                int k = I(f[2]); unsigned long long tpl = (unsigned long long)I(f[3]);
                DComp c = { k, tpl, 0, 0, 0, 0 };
                if (k == 1) { c.si = new SimpleDeviationComp(devT[tpl].si); c.b = c.si; }
                else if (k == 2) { c.so = new SoldierDeviationComp(devT[tpl].so); c.b = c.so; }
                else { c.t = new TargetDeviationComp(devT[tpl].t); c.b = c.t; }
                c.b->m_initObject = arm;
                devC.push_back(c);
            }
            else if (sub == "call")
            {
                size_t c = size_t(I(f[2]));
                DComp& d = devC[c];
                const std::string& call = f[3];
                std::string said;
                if (call == "zoom")
                {
                    if (d.kind == 2) d.b->setZoom(I(f[4]));
                }
                else if (call == "ai")
                {
                    float v = F(f[4]);
                    if (d.kind == 1) static_cast<SimpleDeviationComp*>(d.b)->setAIDeviation(v);
                    else if (d.kind == 2) static_cast<SoldierDeviationComp*>(d.b)->setAIDeviation(v);
                    else static_cast<TargetDeviationComp*>(d.b)->setAIDeviation(v);
                }
                else if (call == "fixed")
                {
                    if (d.kind == 3) { Vec3 dir = { F(f[5]), F(f[6]), F(f[7]) }; d.b->setProjectileDeviationFixed(dir, I(f[4])); }
                }
                else if (call == "disable")
                {
                    if (d.kind == 2) d.b->disable();
                }
                else if (call == "reset")
                {
                    if (d.kind == 2) d.b->reset();
                }
                else if (call == "update")
                {
                    if (d.kind == 1)
                    {
                        io::PlayerInput input = {};
                        d.b->updateDeviation(input, false, B(f[4]));
                    }
                }
                else if (call == "get")
                {
                    if (d.kind == 1)
                        said = bits(d.b->getDeviation()) + " " + bits(d.b->getMinDeviation()) + " " + bits(d.b->getMaxDeviation());
                    else if (d.kind == 2)
                        said = bits(d.b->getDeviation()) + " " + bits(d.b->getMinDeviation()) + " " + bits(d.b->getMaxDeviation());
                    else
                        said = bits(d.b->getDeviation()) + " " + bits(d.b->getMaxDeviation());
                }
                std::printf("%s|%s\n", said.c_str(), devShow().c_str());
            }
        }
        else if (op == "rec")
        {
            const std::string& sub = f[1];
            if (sub == "tpl")
            {
                int k = I(f[2]);
                RecTpl t = { k, 0, 0 };
                if (k == 0) t.w = new WeaponBasedRecoilCompTemplate();
                else t.s = new SoldierBasedRecoilCompTemplate();
                recT.push_back(t);
            }
            else if (sub == "set")
            {
                bool ok = setRecProp(recT[size_t(I(f[2]))], f);
                std::printf("%s|%s\n", ok ? "1" : "0", recShow().c_str());
            }
            else if (sub == "build")
            {
                if (recT[size_t(I(f[2]))].kind == 1) recT[size_t(I(f[2]))].s->setTemplate(0);
                std::printf("|%s\n", recShow().c_str());
            }
            else if (sub == "new")
            {
                int k = I(f[2]); unsigned long long tpl = (unsigned long long)I(f[3]);
                RComp c = { k, tpl, 0, 0, 0 };
                if (k == 0) { c.w = new WeaponBasedRecoilComp(recT[tpl].w); c.b = c.w; }
                else { c.s = new SoldierBasedRecoilComp(recT[tpl].s); c.b = c.s; }
                c.b->m_initObject = arm;
                recC.push_back(c);
            }
            else if (sub == "call")
            {
                size_t c = size_t(I(f[2]));
                RComp& r = recC[c];
                const std::string& call = f[3];
                std::string said;
                if (call == "zoom") { if (r.kind == 1) r.b->setZoom(I(f[4])); }
                else if (call == "reset") { if (r.kind == 1) r.b->reset(); }
                else if (call == "disable") { if (r.kind == 1) r.b->disable(); }
                else if (call == "get")
                {
                    if (r.kind == 1)
                        said = bits(r.b->getRecoilForceModifier()) + " " + bits(r.b->getPitchRecoil()) + " " + bits(r.b->getYawRecoil()) + " "
                             + b(r.b->getGoBackOnRecoil()) + " " + b(r.b->getHasRandomRecoilForce());
                }
                std::printf("%s|%s\n", said.c_str(), recShow().c_str());
            }
        }
        else if (op == "zoom")
        {
            const std::string& sub = f[1];
            if (sub == "tpl")
            {
                int k = I(f[2]);
                ZoomTpl t = { k, 0, 0 };
                if (k == 0) t.d = new DefaultZoomCompTemplate();
                else t.t = new ToggleCameraCompTemplate();
                zoomT.push_back(t);
            }
            else if (sub == "set")
            {
                bool ok = setZoomProp(zoomT[size_t(I(f[2]))], f);
                std::printf("%s|%s\n", ok ? "1" : "0", zoomShow().c_str());
            }
            else if (sub == "new")
            {
                int k = I(f[2]); unsigned long long tpl = (unsigned long long)I(f[3]);
                ZComp c = { k, tpl, 0, 0, 0 };
                if (k == 0) { c.d = new DefaultZoomComp(zoomT[tpl].d); c.b = c.d; }
                else { c.t = new ToggleCameraComp(zoomT[tpl].t); c.b = c.t; }
                c.b->m_initObject = arm;
                zoomC.push_back(c);
            }
            else if (sub == "call")
            {
                size_t c = size_t(I(f[2]));
                ZComp& z = zoomC[c];
                const std::string& call = f[3];
                std::string said;
                if (z.kind == 0)
                {
                    if (call == "busy") { WorldPref::resetTickCount(unsigned(I(f[4]))); said = b(z.b->busy()); }
                    else if (call == "signal") said = b(z.b->getSignalToggle());
                    else if (call == "mouse") said = bits(z.b->getMouseSpeedMod());
                    else if (call == "factor") said = bits(z.d->getZoomFactor(unsigned(I(f[4]))));
                    else if (call == "cameranr") said = it(z.b->getCameraNr());
                    else if (call == "firecomplete") z.b->fireComplete(0);
                    else if (call == "reload") { WorldPref::resetTickCount(unsigned(I(f[4]))); z.b->reload(ReloadState(0)); }
                    else if (call == "reset") z.b->reset();
                    else if (call == "toggle") { WorldPref::resetTickCount(unsigned(I(f[5]))); z.b->toggle(TemplateMessage(I(f[4]))); }
                    else if (call == "alloweffects") said = b(z.b->allowEffects());
                }
                else
                {
                    if (call == "reset") z.b->reset();
                    else if (call == "prev") said = it(z.b->getPrevCameraId());
                    else if (call == "cameranr") said = it(z.b->getCameraNr());
                    else if (call == "changeid") said = it(z.b->getChangeCameraId());
                    else if (call == "fireallowed") said = b(z.t->fireAllowed());
                    else if (call == "seek") said = b(z.b->allowTargetSeek());
                }
                std::printf("%s|%s\n", said.c_str(), zoomShow().c_str());
            }
        }
        else if (op == "anim")
        {
            const std::string& sub = f[1];
            if (sub == "tpl")
            {
                int k = I(f[2]);
                AnimTpl t = { k, 0, 0 };
                if (k == 0) t.d = new DefaultAnimationCompTemplate();
                else t.t = new ThrownAnimationCompTemplate();
                animT.push_back(t);
            }
            else if (sub == "set")
            {
                bool ok = setAnimProp(animT[size_t(I(f[2]))], f);
                std::printf("%s|%s\n", ok ? "1" : "0", animShow().c_str());
            }
            else if (sub == "new")
            {
                int k = I(f[2]); unsigned long long tpl = (unsigned long long)I(f[3]);
                AComp c = { k, tpl, 0, 0, 0 };
                if (k == 0) { c.d = new DefaultAnimationComp(animT[tpl].d); c.b = c.d; }
                else { c.t = new ThrownAnimationComp(animT[tpl].t); c.b = c.t; }
                c.b->m_initObject = arm;
                animC.push_back(c);
            }
            else if (sub == "call")
            {
                size_t c = size_t(I(f[2]));
                AComp& a = animC[c];
                const std::string& call = f[3];
                std::string said;
                if (a.kind == 0)
                {
                    if (call == "requestfire") said = b(a.b->requestFire(B(f[4]), B(f[5])));
                    else if (call == "signal") said = b(a.b->getSignalDelayShiftStarted());
                    else if (call == "busy") said = b(a.b->busy());
                    else if (call == "ammo") a.b->setAmmoLeft(I(f[4]));
                    else if (call == "disable") a.b->disable();
                    else if (call == "firecomplete") a.b->fireComplete(0);
                    else if (call == "update") { WorldPref::resetTickCount(unsigned(I(f[4]))); a.b->updateComponent(1.0f / 30.0f, 0); }
                    else if (call == "postfire") { WeaponFireEvent e = {}; a.b->postFire(e); said = "00"; }
                }
                else
                {
                    if (call == "signal") said = b(a.b->getSignalDelayShiftStarted());
                    else if (call == "enable") a.t->enable();
                    else if (call == "disable") { a.t->disable(); said = "0"; }
                }
                std::printf("%s|%s\n", said.c_str(), animShow().c_str());
            }
        }
        else if (op == "targ")
        {
            const std::string& sub = f[1];
            if (sub == "tpl")
            {
                int k = I(f[2]);
                TargTpl t = { k, 0, 0, 0, 0 };
                if (k == 1) { t.si = new SimpleTargetCompTemplate(); t.b = t.si; }
                else if (k == 2) { t.mu = new MultiFireArmTargetCompTemplate(); t.b = t.mu; }
                else { t.lp = new LPTargetCompTemplate(); t.b = t.lp; }
                targT.push_back(t);
            }
            else if (sub == "set")
            {
                bool ok = setTargProp(targT[size_t(I(f[2]))], f);
                std::printf("%s|%s\n", ok ? "1" : "0", targShow().c_str());
            }
            else if (sub == "new")
            {
                int k = I(f[2]); unsigned long long tpl = (unsigned long long)I(f[3]);
                TComp c = { k, tpl, 0, 0, 0, 0 };
                TargTpl& t = targT[tpl];
                if (k == 0) { c.b = new TargetComp(t.b); }
                else if (k == 1) { c.si = new SimpleTargetComp(t.si); c.b = c.si; }
                else if (k == 2) { c.mu = new MultiFireArmTargetComp(t.mu); c.b = c.mu; }
                else { c.lp = new LPTargetComp(t.lp); c.b = c.lp; }
                c.b->m_initObject = arm;
                targC.push_back(c);
            }
            else if (sub == "call")
            {
                size_t c = size_t(I(f[2]));
                TComp& tc = targC[c];
                const std::string& call = f[3];
                std::string said;
                if (call == "zoom") tc.b->setZoom(I(f[4]));
                else if (call == "state") tc.b->setWeaponState(unsigned(I(f[4])));
                else if (call == "seek") tc.b->setAllowTargetSeek(B(f[4]));
                else if (call == "fire") said = std::string(b(tc.b->TargetComp::requestFire(B(f[4]), B(f[5])))) + "0";
                else if (call == "clear") tc.b->TargetComp::setTargetObject(0, B(f[4]), 0);
                else if (call == "reload") tc.b->reload(ReloadState(0));
                else if (call == "enable") { tc.b->m_lockVehicle = WeakPtr<IObject>(); tc.b->m_zoomed = false; }
                else if (call == "disable") tc.b->TargetComp::setTargetObject(0, false, 0);
                else if (call == "init")
                {
                    if (tc.kind != 3) { WeaponInitEvent e = {}; tc.b->initComponent(e); }
                }
                else if (call == "get")
                {
                    bool sig = tc.b->getSignalChangeTarget();
                    said = std::string(b(tc.b->isSelectable())) + b(tc.b->requestReload(false)) + b(tc.b->busy()) + bits(tc.b->getDynamicVelocity())
                         + b(tc.b->getLaunched()) + b(sig) + b(tc.b->hasTargetLock()) + " " + (tc.b->m_targetObject.get() ? "0" : "-")
                         + " " + it(tc.b->getTargetObjectNetworkId())
                         + " " + it(int(tc.b->getTargetInput())) + " " + it(tc.b->getWeaponState());
                    if (tc.kind == 1) said = bits(tc.b->getDynamicVelocity()) + " " + said;
                }
                std::printf("%s|%s\n", said.c_str(), targShow().c_str());
            }
        }
        else
            std::printf("what %s|\n", op.c_str());
    }
    return 0;
}
