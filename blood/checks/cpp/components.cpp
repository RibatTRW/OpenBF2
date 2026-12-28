// Drives the five HUD component templates and runtime components from
// Code/BF2/Game/Objects/{Warning,Ability,Help,Weapon,Vehicle}HudCompTemplate.cpp and prints
// every accessor, every generated template script and the sound calls of the runtime parts.
// checks/programs/check_components prints the same lines from blood/pkg/menu/variables/components.blood.
#include <cmath>
#include <sstream>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "Core/BuildConfig.h"
#include "Game/Objects/WarningHudCompTemplate.h"
#include "Game/Objects/AbilityHudCompTemplate.h"
#include "Game/Objects/HelpHudCompTemplate.h"
#include "Game/Objects/WeaponHudCompTemplate.h"
#include "Game/Objects/VehicleHudCompTemplate.h"
#include "Game/Objects/IAbilityHudComp.h"
#include "Game/Objects/IWeaponHudComp.h"
#include "Game/Objects/IVehicleHudComp.h"
#include "Sound/BfSound.h"
#include "IO/Stream/IStream.h"

namespace dice { namespace hfe {
namespace hud { class BF2HudManager; }
hud::BF2HudManager* hudManager = nullptr;
IBfSound* g_bfSound = nullptr;
namespace world {
struct LogSound : BfSoundNull {
    void playSound(const std::string& s) override { *log += "P " + s + "|"; }
    void stopSound(const std::string& s) override { *log += "S " + s + "|"; }
    std::string* log = nullptr;
};
}
}}
using namespace dice::hfe;
using namespace dice::hfe::world;

static std::string soundLog;
static std::string takeLog() { std::string out = soundLog; soundLog.clear(); return out; }

struct Sink : io::IStream {
    std::string data;
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 0; }
    void* queryInterface(unsigned int) const override { return (void*)this; }
    unsigned int read(void*, unsigned int) override { return 0; }
    unsigned int write(const void* p, unsigned int n) override { data.append((const char*)p, n); return n; }
    int skip(unsigned int) override { return 0; }
    int getAvailableBytes() override { return 0; }
    io::IStream* clone() override { return nullptr; }
    bool canRead() override { return false; }
    bool canWrite() override { return true; }
};

static void script(const char* tag, bool ok, const Sink& s) {
    std::printf("script %s ok=%d\n%s[/script]\n", tag, ok ? 1 : 0, s.data.c_str());
}
static const char* bt(bool v) { return v ? "1" : "0"; }

int main() {
    LogSound* sound = new LogSound;
    sound->log = &soundLog;
    g_bfSound = sound;
    Sink sink;

    // ---- WarningHud ----
    {
        WarningHudCompTemplate t;
        Sink s; bool ok = t.makeScript(&s); script("warning_default", ok, s);
        std::printf("warning %d|%s|%s|%s\n", t.getWarningType(), t.getFirstWarningSound().c_str(),
                    t.getSecondWarningSound().c_str(), t.getWarningIcon().c_str());
        t.setWarningType(2); t.setFirstWarningSound("snd_w1"); t.setSecondWarningSound("snd_w2");
        t.setWarningIcon("icon_w");
        std::printf("warning %d|%s|%s|%s\n", t.getWarningType(), t.getFirstWarningSound().c_str(),
                    t.getSecondWarningSound().c_str(), t.getWarningIcon().c_str());
        s = Sink(); ok = t.makeScript(&s); script("warning_changed", ok, s);
        WarningHudComp c(&t);
        c.m_warningState = (WarningState)0;
        takeLog();
        c.setWarningState((WarningState)1);
        std::printf("warning_state %d %s\n", (int)c.getWarningState(), takeLog().c_str());
        c.setWarningState((WarningState)2);
        std::printf("warning_state %d %s\n", (int)c.getWarningState(), takeLog().c_str());
        c.setWarningState((WarningState)2);
        std::printf("warning_state %d %s\n", (int)c.getWarningState(), takeLog().c_str());
        c.setWarningState((WarningState)0);
        std::printf("warning_state %d %s\n", (int)c.getWarningState(), takeLog().c_str());
        c.setWarningState((WarningState)1);
        std::printf("warning_state %d %s\n", (int)c.getWarningState(), takeLog().c_str());
        std::printf("warning_info %d|%s|%s|%s\n", c.getHudInfo()->warningType,
                    c.getHudInfo()->firstWarningSound.c_str(), c.getHudInfo()->secondWarningSound.c_str(),
                    c.getHudIcons()->c_str());
    }

    // ---- AbilityHud ----
    {
        AbilityHudCompTemplate t;
        Sink s; bool ok = t.makeScript(&s); script("ability_default", ok, s);
        std::printf("ability %s|%s|%s\n", t.getHealingSound().c_str(), t.getRepairingSound().c_str(),
                    t.getAmmoSound().c_str());
        t.setHealingSound("snd_h"); t.setRepairingSound("snd_r"); t.setAmmoSound("snd_a");
        std::printf("ability %s|%s|%s\n", t.getHealingSound().c_str(), t.getRepairingSound().c_str(),
                    t.getAmmoSound().c_str());
        s = Sink(); ok = t.makeScript(&s); script("ability_changed", ok, s);
        IAbilityHudComp* c = static_cast<IAbilityHudComp*>(t.createComponent());
        takeLog();
        c->setHealingActive(true); c->setHealingActive(true); c->setRepairingActive(true);
        c->setAmmoActive(true); c->setGetHealActive(true); c->setGetRepairActive(true);
        c->setGetAmmoActive(true); c->setGetHealActive(true);
        std::printf("ability_state %d%d%d %s\n", (int)c->isPlayingHealSound(),
                    (int)c->isPlayingRepairSound(), (int)c->isPlayingAmmoSound(), takeLog().c_str());
        c->setHealingActive(false); c->setRepairingActive(false); c->setAmmoActive(false);
        std::printf("ability_state %d%d%d %s\n", (int)c->isPlayingHealSound(),
                    (int)c->isPlayingRepairSound(), (int)c->isPlayingAmmoSound(), takeLog().c_str());
        c->setHealingActive(true); c->setRepairingActive(true); c->setAmmoActive(true);
        c->setGetHealActive(true); c->setGetRepairActive(true); c->setGetAmmoActive(true);
        takeLog();
        c->forceStopAllSound();
        std::printf("ability_state %d%d%d %s\n", (int)c->isPlayingHealSound(),
                    (int)c->isPlayingRepairSound(), (int)c->isPlayingAmmoSound(), takeLog().c_str());
        c->setGetHealActive(false); c->setGetRepairActive(false); c->setGetAmmoActive(false);
        std::printf("ability_state %d%d%d %s\n", (int)c->isPlayingHealSound(),
                    (int)c->isPlayingRepairSound(), (int)c->isPlayingAmmoSound(), takeLog().c_str());
    }

    // ---- HelpHud ----
    {
        HelpHudCompTemplate t;
        Sink s; bool ok = t.makeScript(&s); script("help_default", ok, s);
        std::printf("help_flags %d%d%d%d%d%d%d %d\n", t.m_isActive, t.m_altIsActive, t.m_lowArmorIsActive,
                    t.m_lowAmmoIsActive, t.m_closeToNeutralIsActive, t.m_closeToFriendlyIsActive,
                    t.m_closeToEnemyIsActive, t.getCloseToDistance());
        t.setHelpStringKey("hk"); t.setHelpSoundKey("hs"); t.setAltHelpStringKey("ahk");
        t.setAltHelpSoundKey("ahs"); t.setLowArmorHelpSoundKey("las"); t.setLowArmorHelpStringKey("lak");
        t.setLowAmmoHelpSoundKey("lms"); t.setLowAmmoHelpStringKey("lmk");
        t.setCloseToHelpStringKeyNeutral("cns"); t.setCloseToHelpSoundKeyNeutral("cnsnd");
        t.setCloseToHelpStringKeyFriendly("cfs"); t.setCloseToHelpSoundKeyFriendly("cfsnd");
        t.setCloseToHelpStringKeyEnemy("ces"); t.setCloseToHelpSoundKeyEnemy("cesnd");
        t.setCloseToDistance(30);
        std::printf("help %s|%s|%s|%s|%s|%s|%s|%s|%s|%s|%s|%s|%s|%s|%d\n",
            t.getHelpStringKey().c_str(), t.getHelpSoundKey().c_str(), t.getAltHelpStringKey().c_str(),
            t.getAltHelpSoundKey().c_str(), t.getLowArmorHelpSoundKey().c_str(),
            t.getLowArmorHelpStringKey().c_str(), t.getLowAmmoHelpSoundKey().c_str(),
            t.getLowAmmoHelpStringKey().c_str(), t.getCloseToHelpStringKeyNeutral().c_str(),
            t.getCloseToHelpSoundKeyNeutral().c_str(), t.getCloseToHelpStringKeyFriendly().c_str(),
            t.getCloseToHelpSoundKeyFriendly().c_str(), t.getCloseToHelpStringKeyEnemy().c_str(),
            t.getCloseToHelpSoundKeyEnemy().c_str(), t.getCloseToDistance());
        std::printf("help_flags %d%d%d%d%d%d%d %d\n", t.m_isActive, t.m_altIsActive, t.m_lowArmorIsActive,
                    t.m_lowAmmoIsActive, t.m_closeToNeutralIsActive, t.m_closeToFriendlyIsActive,
                    t.m_closeToEnemyIsActive, t.getCloseToDistance());
        s = Sink(); ok = t.makeScript(&s); script("help_changed", ok, s);
        HelpHudComp c(&t);
        c.setIsActive(false); c.setAltIsActive(false); c.setLowArmorIsActive(false);
        c.setLowAmmoIsActive(false);
        std::printf("help_flags %d%d%d%d%d%d%d %d\n", t.m_isActive, t.m_altIsActive, t.m_lowArmorIsActive,
                    t.m_lowAmmoIsActive, t.m_closeToNeutralIsActive, t.m_closeToFriendlyIsActive,
                    t.m_closeToEnemyIsActive, t.getCloseToDistance());
        c.setCloseToIsActive(1, 0, false); c.setCloseToIsActive(1, 1, false);
        c.setCloseToIsActive(1, 2, false);
        std::printf("help_flags %d%d%d%d%d%d%d %d\n", t.m_isActive, t.m_altIsActive, t.m_lowArmorIsActive,
                    t.m_lowAmmoIsActive, t.m_closeToNeutralIsActive, t.m_closeToFriendlyIsActive,
                    t.m_closeToEnemyIsActive, t.getCloseToDistance());
        c.setCloseToIsActive(1, 0, true); c.setCloseToIsActive(2, 2, true); c.setCloseToIsActive(2, 1, true);
        int pairs[3][2] = {{1,0},{2,2},{2,1}};
        for (int i = 0; i < 3; ++i) {
            int r = pairs[i][0], o = pairs[i][1];
            std::printf("help_close %d %d %d %s %s\n", r, o, (int)c.getIsCloseToActive(r, o),
                        c.getCloseToHelpStringKey(r, o).c_str(), c.getCloseToHelpSoundKey(r, o).c_str());
        }
    }

    // ---- WeaponHud ----
    {
        WeaponHudCompTemplate t;
        Sink s; bool ok = t.makeScript(&s); script("weapon_default", ok, s);
        auto dump = [&]() {
            std::printf("weapon_int %d|%d|%d|%d|%d|%d\n", t.getGuiIndex(), t.getAltGuiIndex(),
                t.getCrosshairIconSize(), t.getDeviationFactor(), t.getMaxVisualDeviation(), t.getMinVisualDeviation());
            std::printf("weapon_name %s|%s|%s|%s\n", t.getHudName().c_str(), t.getHudSid().c_str(),
                t.getWeaponIcon().c_str(), t.getAltWeaponIcon().c_str());
            std::printf("weapon_icons %s|%s|%s|%s|%s|%s|%s|%s\n", t.getSpecialAbilityIcon().c_str(),
                t.getSelectIcon().c_str(), t.getCrosshairIcon().c_str(), t.getAltCrosshairIcon().c_str(),
                t.getAmmoBarFrontIcon().c_str(), t.getAmmoBarBackIcon().c_str(), t.getClipIcon().c_str(),
                t.getAmmoIcon().c_str());
            std::printf("weapon_bool %d%d%d%d%d%d%d%d%d%d%d\n", t.getEnableMouse(), t.getHasFireRate(),
                t.getHasMag(), t.getHasRangeFinder(), t.getSwitchGuiOnCamera(), t.getShowAmmo(),
                t.getShowClips(), t.getShowInfo(), t.getDisableOnSprint(), t.getDisplaySelectOnActivation(),
                t.getEnablePostProcessingOnGuiIndex() == -1 ? 0 : 1);
            std::printf("weapon_snd %s|%s|%s\n", t.getFirstLockSound().c_str(),
                t.getSecondLockSound().c_str(), t.getOverheatSound().c_str());
            std::printf("weapon_modes");
            for (int m : {-1, 1, 2, 3}) std::printf(" %d:%d", m, (int)t.getShowOnCamMode(m));
            std::printf("\n");
        };
        dump();
        t.setGuiIndex(7); t.setAltGuiIndex(3); t.setHudName("wname");
        std::printf("weapon_sid %s %s\n", t.getHudName().c_str(), t.getHudSid().c_str());
        t.setHudSid("wsid");
        std::printf("weapon_sid %s %s\n", t.getHudName().c_str(), t.getHudSid().c_str());
        t.setEnableMouse(true); t.setWeaponIcon("wi"); t.setAltWeaponIcon("awi");
        t.setSpecialAbilityIcon("sai"); t.setSelectIcon("si"); t.setCrosshairIcon("ci");
        t.setCrosshairIconSize(48); t.setAltCrosshairIcon("aci"); t.setAmmoBarFrontIcon("abf");
        t.setAmmoBarBackIcon("abb"); t.setClipIcon("cl"); t.setAmmoIcon("ai"); t.setHasFireRate(false);
        t.setHasMag(false); t.setHasRangeFinder(true); t.setSwitchGuiOnCamera(true);
        t.setShowOnCamMode(2); t.addShowOnCamMode(3); t.addShowOnCamMode(-1);
        t.setShowAmmo(false); t.setShowClips(false); t.setDeviationFactor(20);
        t.setMaxVisualDeviation(500); t.setMinVisualDeviation(5);
        t.setEnablePostProcessingOnGuiIndex(4); t.setFirstLockSound("fls"); t.setSecondLockSound("sls");
        t.setOverheatSound("ohs"); t.setShowInfo(false); t.setDisableOnSprint(true);
        t.setDisplaySelectOnActivation(true);
        dump();
        s = Sink(); ok = t.makeScript(&s); script("weapon_changed", ok, s);
        IWeaponHudComp* c = static_cast<IWeaponHudComp*>(t.createComponent());
        c->setObject(nullptr);
        takeLog();
        c->setLockState((WarningState)1);
        std::printf("weapon_lock %d %s\n", (int)c->getLockState(), takeLog().c_str());
        c->setLockState((WarningState)2);
        std::printf("weapon_lock %d %s\n", (int)c->getLockState(), takeLog().c_str());
        c->setLockState((WarningState)2);
        std::printf("weapon_lock %d %s\n", (int)c->getLockState(), takeLog().c_str());
        c->setLockState((WarningState)0);
        std::printf("weapon_lock %d %s\n", (int)c->getLockState(), takeLog().c_str());
        c->playOverheatSound();
        std::printf("weapon_overheat %s\n", takeLog().c_str());
    }

    // ---- VehicleHud ----
    {
        VehicleHudCompTemplate t;
        Sink s; bool ok = t.makeScript(&s); script("vehicle_default", ok, s);
        auto dump = [&]() {
            std::printf("vehicle_int %d|%d|%d|%d|%d|%d|%d\n", t.getGuiIndex(), t.getMiniMapIconSize(),
                t.getSpottedIconSize(), t.getMaxClimbSpeed(), t.getVehicleType(),
                t.getEnablePostProcessingOnGuiIndex(), t.m_vehicleHudInfo.miniMapIconLeaderSizeValue);
            std::printf("vehicle_name %s|%s|%s|%s|%s\n", t.getHudName().c_str(), t.getHudSid().c_str(),
                t.getMiniMapIcon().c_str(), t.getTypeIcon().c_str(), t.getSpottedIcon().c_str());
            std::printf("vehicle_bool %d%d%d%d%d%d%d%d%d%d%d\n", t.getHasTurretIcon(), t.getShowCrossHair(),
                t.getShowInfo(), t.getIsCoDriver(), t.getUsePlayerIcon(), t.getUseChildHud(),
                t.getStandardHelpEnabled(), t.getUseSelectionIcons(), t.getDisplaySelectionOnEnter(),
                t.getUseVehicleCommRose(), t.getDisableOnSprint());
            std::printf("vehicle_leader %s\n", t.getMiniMapIconLeaderSize().c_str());
            std::printf("vehicle_sounds %s|%s\n", t.getPantingSound().c_str(), t.getInjurySound().c_str());
            std::ostringstream pos; Vec2 p = t.getVehicleIconPos(); pos << p.x << "/" << p.y;
            std::printf("vehicle_pos %s\n", pos.str().c_str());
            std::printf("vehicle_icons %d|%d", t.getVehicleIconNumber(), t.getAbilityIconNumber());
            for (int k = 0; k < 2; ++k) {
                if (k < t.getVehicleIconNumber()) std::printf(" v%s", ((std::string*)t.getVehicleIcon(k))->c_str());
                if (k < t.getAbilityIconNumber()) std::printf(" a%s", ((std::string*)t.getAbilityIcon(k))->c_str());
            }
            std::printf("\n");
        };
        dump();
        t.setGuiIndex(9); t.setHudName("vname");
        std::printf("vehicle_sid %s %s\n", t.getHudName().c_str(), t.getHudSid().c_str());
        t.setHudSid("vsid");
        std::printf("vehicle_sid %s %s\n", t.getHudName().c_str(), t.getHudSid().c_str());
        t.setVehicleIcon("vi0"); t.addVehicleIcon("vi1");
        t.setAbilityIcon("ai0"); t.addAbilityIcon("ai1");
        std::printf("vehicle_icons %d|%d|%s|%s|%s|%d|%d|%s|%s|%s\n",
            t.getVehicleIconNumber(), t.getAbilityIconNumber(),
            ((std::string*)t.getVehicleIcon(0))->c_str(), ((std::string*)t.getVehicleIcon(1))->c_str(),
            ((std::string*)t.getVehicleIcon(5))->c_str(),
            t.getAbilityIconNumber(), t.getAbilityIconNumber(),
            ((std::string*)t.getAbilityIcon(0))->c_str(), ((std::string*)t.getAbilityIcon(1))->c_str(),
            ((std::string*)t.getAbilityIcon(5))->c_str());
        t.setShowCrossHair(false); t.setUsePlayerIcon(true); t.setDisableOnSprint(true);
        t.setUseChildHud(true); t.setStandardHelpEnabled(false);
        t.setVehicleIconPos(Vec2{1.5f, -2.25f}); t.setHasTurretIcon(true); t.setShowInfo(false);
        t.setIsCoDriver(true); t.setShowOnCamMode(2); t.addShowOnCamMode(3);
        t.setMiniMapIcon("mmi"); t.setTypeIcon("ti"); t.setMiniMapIconSize(24);
        t.setMiniMapIconLeaderSize("Small");
        std::printf("vehicle_leader %d|%s\n", t.m_vehicleHudInfo.miniMapIconLeaderSizeValue, t.getMiniMapIconLeaderSize().c_str());
        t.setMiniMapIconLeaderSize("LARGE");
        std::printf("vehicle_leader %d|%s\n", t.m_vehicleHudInfo.miniMapIconLeaderSizeValue, t.getMiniMapIconLeaderSize().c_str());
        t.setMiniMapIconLeaderSize("bogus");
        std::printf("vehicle_leader %d|%s\n", t.m_vehicleHudInfo.miniMapIconLeaderSizeValue, t.getMiniMapIconLeaderSize().c_str());
        t.setMiniMapIconLeaderSize("Medium");
        t.setSpottedIcon("spi"); t.setSpottedIconSize(20); t.setMaxClimbSpeed(15);
        t.setEnablePostProcessingOnGuiIndex(6); t.setVehicleType(3); t.setUseSelectionIcons(false);
        t.setDisplaySelectionOnEnter(true); t.setUseVehicleCommRose(false);
        t.setPantingSound("psnd"); t.setInjurySound("isnd");
        dump();
        s = Sink(); ok = t.makeScript(&s); script("vehicle_changed", ok, s);
        t.setMiniMapIconLeaderSize("Small");
        s = Sink(); ok = t.makeScript(&s); script("vehicle_small", ok, s);
        IVehicleHudComp* c = static_cast<IVehicleHudComp*>(t.createComponent());
        c->setObject(nullptr);
        takeLog();
        std::printf("vehicle_comp %s|%s|%s|%s %d\n", c->getVehicleIcon(0).c_str(), c->getVehicleIcon(1).c_str(),
                    c->getVehicleIcon(5).c_str(), c->getAbilityIcon(1).c_str(),
                    c->getShowOnCamMode(3) ? 1 : 0);
        c->playingPantingSound(true);
        std::printf("vehicle_panting %d %s\n", (int)c->getIsPlayingPantingSound(), takeLog().c_str());
        c->playInjurySound();
        std::printf("vehicle_injury %s\n", takeLog().c_str());
    }
    return 0;
}
