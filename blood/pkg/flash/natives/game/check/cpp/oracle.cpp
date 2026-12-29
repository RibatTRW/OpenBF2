// The C++ side of the F3 comparison: drives the shipped SwiffPlayer.cpp natives against a
// scripted stand-in host and prints every host call and every answer.
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <iostream>
#include <map>
#include <typeinfo>
#include <algorithm>
#include <ctime>
#include "fake_bases.h"
#include "Core/ClassManager.h"
#include "External/gameswf/SwiffPlayer/SwiffPlayer.h"
#include "External/gameswf/SwiffPlayer/PunkBusterMenu.h"
#include "Platform/Host/ClientHost.h"
namespace dice { namespace hfe {
IClassManager* classManager = 0;
namespace host {
ClientHost& ClientHost::instance() { alignas(ClientHost) static unsigned char buf[sizeof(ClientHost)] = {}; return *reinterpret_cast<ClientHost*>(buf); }
void ClientHost::setCursor(void*) {}
unsigned int ClientHost::modifierFlags() const { return 0; }
unsigned short ClientHost::consumeAsyncEnterState() { return 0; }
}
} }
extern void* g_swiff_player_raw asm("_ZN4dice3hfe2uiL21g_swiffPlayerInstanceE");
static std::string g_out;
static bool g_birth_year_query = false;
static bool g_active_player_call = false;
static int g_disc = 1, g_online = 1, g_create = 1, g_select = 1, g_unlock = 1, g_fav = 1, g_hist = 1, g_mods = 2, g_mod_at = 1;
static ISwiffHost* g_host = 0;
static IBase* g_p_unlocks = 0;
static IBase* g_p_unlock_info = 0;
static IBase* g_p_mod_info = 0;
static IBase* g_p_search = 0;
static IBase* g_p_team = 0;
static std::string esc(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        if (c == '\\') o += "\\\\";
        else if (c == '"') o += "\\\"";
        else if (c == ',' || c == ']' || c == '[' || c == ';' || c == '|') { o += '\\'; o += (char)c; }
        else if (c == '\n') o += "\\n";
        else if (c == '\r') o += "\\r";
        else o += (char)c;
    }
    return o;
}
static std::string dS(const std::string& s) { return "T:\"" + esc(s) + "\""; }
static std::string dW(long long v) { return "W:" + std::to_string(v); }
static std::string dB(bool v) { return std::string("B:") + (v ? "1" : "0"); }
static std::string dF(double v) { char b[64]; std::snprintf(b, sizeof b, "F:%.17g", v); return b; }
static std::string dL(const std::vector<std::string>& v) {
    std::string o = "L:[";
    for (size_t i = 0; i < v.size(); ++i) { if (i) o += ","; o += v[i]; }
    o += "]"; return o;
}
static void log_call(const std::string& name, const std::vector<std::string>& args) {
    g_out += "CALL " + name;
    for (auto& a : args) g_out += " " + a;
    g_out += "\n";
}
static const char* kKeys[] = {"BFHQ_antitarget"};
struct FakeHost : NullISwiffHost {
    bool disc() { return g_disc != 0; }
    const std::string& getServerMod() override { log_call("ISwiffHost.getServerMod", {}); static std::string s = "pbmod"; return s; }
    std::string getServerListKind() override { log_call("ISwiffHost.getServerListKind", {}); return "internet"; }
    int getSelectedPlayerId() override { log_call("ISwiffHost.getSelectedPlayerId", {}); return 42; }
    std::string getSelectedPlayerName() override { log_call("ISwiffHost.getSelectedPlayerName", {}); return "statNick"; }
    void setSelectedPlayerId(int id) override { log_call("ISwiffHost.setSelectedPlayerId", {dW(id)}); }
    bool getLocalizedString(std::wstring& out, const std::string& key) override {
        log_call("ISwiffHost.getLocalizedString", {dS(key)});
        std::string v = "loc:" + key;
        out.assign(v.begin(), v.end());
        return true;
    }
    bool popLastMessage(SwiffHostMessage& out, bool remove) override {
        log_call("ISwiffHost.popLastMessage", {dB(remove)});
        out.type = 2; out.code = 404; out.text = "hello";
        return true;
    }
    bool removeLastMessage() override { log_call("ISwiffHost.removeLastMessage", {}); return true; }
    bool setMessagesEnabled(bool e) override { log_call("ISwiffHost.setMessagesEnabled", {dB(e)}); return true; }
    void clearMessages() override { log_call("ISwiffHost.clearMessages", {}); }
    bool postMessage(const SwiffHostMessage& m) override {
        log_call("ISwiffHost.postMessage", { dL({dW(m.type), dW(m.code), dS(m.text)}) });
        return true;
    }
    void* getCursor(int which) override { log_call("ISwiffHost.getCursor", {dW(which)}); return which ? (void*)1 : (void*)0; }
    bool setBusy(int busy) override { log_call("ISwiffHost.setBusy", {dW(busy)}); return true; }
    void clearBusy() override { log_call("ISwiffHost.clearBusy", {}); }
    bool checkDisc() override { log_call("ISwiffHost.checkDisc", {}); return disc(); }
    void reportNoDisc() override { log_call("ISwiffHost.reportNoDisc", {}); }
    void handleProfileTransition(const std::string& t) override { log_call("ISwiffHost.handleProfileTransition", {dS(t)}); }
    std::string getStorageString(const std::string& key, const std::string& fb) override {
        log_call("ISwiffHost.getStorageString", {dS(key), dS(fb)}); return "";
    }
    bool getPlayerStatsRecord(int playerId, SwiffPlayerStatsRecord& r) override {
        log_call("ISwiffHost.getPlayerStatsRecord", {dW(playerId)});
        r.playerId = playerId; r.nick = "statNick"; r.scor = 100; r.wins = 7; r.loss = 3;
        r.jond = "2020"; r.lbtl = "2021"; r.twsc = 10; r.cpcp = 1; r.cacp = 2; r.dfcp = 3; r.kila = 4;
        r.heal = 5; r.rviv = 6; r.rsup = 7; r.rpar = 8; r.tgte = 9; r.dkas_dsab = 11; r.cdsc = 12; r.rank = 7;
        r.cmsc = 20; r.kill = 21; r.deth = 22; r.suic = 1; r.ospm = "1.5"; r.klpm = "2.5"; r.dtpm = "0.5";
        r.klpr = "3.0"; r.dtpr = "1.0"; r.bksk = 4; r.wdsk = 2; r.bbrs = 3; r.tcdr = "10m"; r.tsql = "20m";
        r.tsqm = "30m"; r.tlwf = "40m"; r.mvns = "veh"; r.mvks = 5; r.mvrs = 1; r.vmns = "ven"; r.vmks = 6; r.vmrs = 2;
        for (int i = 0; i < 19; ++i) { r.weapons[i].time = "1m"; r.weapons[i].kills = i+1; r.weapons[i].deaths = i+2; r.weapons[i].accuracy = 50+i; r.weapons[i].kd = "1.0"; }
        for (int i = 0; i < 10; ++i) { r.armies[i].time = "2m"; r.armies[i].wins = i+1; r.armies[i].losses = i; r.armies[i].bestRound = i+2; }
        r.osaa = 1;
        for (int i = 0; i < 7; ++i) { r.kits[i].time = "3m"; r.kits[i].kills = 10+i; r.kits[i].deaths = 5+i; r.kits[i].kd = "2.0"; }
        r.vrk = 2;
        for (int i = 0; i < 13; ++i) { r.vehicles[i].time = "4m"; r.vehicles[i].kills = 20+i; r.vehicles[i].deaths = 3+i; r.vehicles[i].kd = "3.0"; r.vehicles[i].roadKills = i; }
        r.fkit = 2; r.fkitTime = "kitT"; r.fveh = 3; r.fvehTime = "vehT"; r.fwea = 4; r.fweaTime = "weaT"; r.fmap = 5; r.fmapTime = "mapT";
        SwiffPlayerStatsMapRow m1; m1.id = 5; m1.wins = 2; m1.losses = 1; m1.time = "5m"; r.maps.push_back(m1);
        SwiffPlayerStatsMapRow m2; m2.id = 99; m2.wins = 1; m2.losses = 2; m2.time = "6m"; r.maps.push_back(m2);
        r.fetchedAt = 1700000000; r.de6 = 1; r.de7 = 2; r.de8 = 3;
        return true;
    }
    int getRankCount() override { log_call("ISwiffHost.getRankCount", {}); return 5; }
    std::string getRankName(int id) override { log_call("ISwiffHost.getRankName", {dW(id)}); return "rank" + std::to_string(id); }
    bool getUnlocks(int playerId, IPlayerUnlocks::UnlockCache* out) override {
        log_call("ISwiffHost.getUnlocks", {dW(playerId)});
        out->field0 = 100; out->field4 = 1; out->available = 2; out->selected = 1;
        out->items.clear();
        out->items.push_back({11, 1}); out->items.push_back({22, 0});
        return true;
    }
    bool getRankInfo(int id, IPlayerRankInfo::RankInfo* out) override {
        log_call("ISwiffHost.getRankInfo", {dW(id)});
        out->timestamp = 100; out->profileId = 42; out->rank = 3; out->change = 1; out->decrease = 0; return true;
    }
    bool clearRankNotification(int id) override { log_call("ISwiffHost.clearRankNotification", {dW(id)}); return true; }
    bool clearServerEntries() override { log_call("ISwiffHost.clearServerEntries", {}); return true; }
    void clearLastFetchId() override { log_call("ISwiffHost.clearLastFetchId", {}); }
    IBase* getPlayerUnlocks() override { log_call("ISwiffHost.getPlayerUnlocks", {}); return g_p_unlocks; }
    IBase* getPlayerUnlockInfo() override { log_call("ISwiffHost.getPlayerUnlockInfo", {}); return g_p_unlock_info; }
    IBase* getModInfo() override { log_call("ISwiffHost.getModInfo", {}); return g_p_mod_info; }
    IBase* getSearchForPlayer() override { log_call("ISwiffHost.getSearchForPlayer", {}); return g_p_search; }
    IBase* getMenuTeamManager() override { log_call("ISwiffHost.getMenuTeamManager", {}); return g_p_team; }
    std::string getModDirectorySetting() override { log_call("ISwiffHost.getModDirectorySetting", {}); return "mods/bf2"; }
    bool getSinglePlayerLevels(std::vector<SwiffSinglePlayerLevel>& out) override {
        log_call("ISwiffHost.getSinglePlayerLevels", {});
        SwiffSinglePlayerLevel a; a.index = 1; a.name = "Wetlands"; a.map = "wetlands"; a.mode = "sp1";
        SwiffSinglePlayerLevel b; b.index = 2; b.name = "Dam"; b.map = "dam"; b.mode = "sp2";
        out.push_back(a); out.push_back(b); return true;
    }
    bool getModCount(int* out) override { log_call("ISwiffHost.getModCount", {}); *out = g_mods; return true; }
    bool getModAt(int index, IModInfo::Mod* out) override {
        log_call("ISwiffHost.getModAt", {dW(index)});
        if (!g_mod_at || index < 0) return false;
        out->path = "mods/bf2/bf2"; out->name = "bf2"; out->title = "BF2"; out->desc = "d"; out->url = "http://x";
        out->music = "m"; out->logo = "l"; out->icon = "i"; out->version = "1.5";
        return true;
    }
    bool getPendingRecord(int* code, std::string& text) override {
        log_call("ISwiffHost.getPendingRecord", {});
        *code = 77; text = "pending"; return true;
    }
    bool getEndOfRoundSummary(SwiffEndOfRoundSummary& out) override {
        log_call("ISwiffHost.getEndOfRoundSummary", {});
        SwiffEndOfRoundSummaryPlayer p1; p1.name = "a"; p1.score = 10; p1.teamScore = 20; p1.kills = 3; p1.deaths = 4; p1.field48 = 5;
        SwiffEndOfRoundSummaryPlayer p2; p2.name = "b"; p2.score = 30; p2.teamScore = 40; p2.kills = 6; p2.deaths = 7; p2.field48 = 8;
        out.teams[0].players.push_back(p1); out.teams[0].players.push_back(p2); out.winner = 1; return true;
    }
    std::vector<SwiffStringIntEntry>* getEntriesEC8() override {
        log_call("ISwiffHost.getEntriesEC8", {});
        static std::vector<SwiffStringIntEntry> e;
        if (e.empty()) { SwiffStringIntEntry a; a.text = "Credit A"; a.value = 10; SwiffStringIntEntry b; b.text = "Credit B"; b.value = 20; e.push_back(a); e.push_back(b); }
        return &e;
    }
};
struct FakeProfile : NullIProfileManager {
    bool createOnlineAccount(const std::string& nick, const std::string& email, const std::string& pw, const std::string& country) override {
        log_call("IProfileManager.createOnlineAccount", {dS(nick), dS(email), dS(pw), dS(country)});
        return g_create != 0 && nick != "fail";
    }
    bool selectProfile(const std::string& name) override { log_call("IProfileManager.selectProfile", {dS(name)}); return g_select != 0 && name != "bad"; }
    OnlineProfile* getCurrentProfile() override {
        log_call("IProfileManager.getCurrentProfile", {});
        static OnlineProfile p;
        p.profiles.clear();
        OnlineProfileEntry a; a.profileId = 42; a.nick = "bob"; a.uniqueNick = "bob";
        OnlineProfileEntry b; b.profileId = 7; b.nick = "ann"; b.uniqueNick = "ann";
        p.email = ""; p.password = ""; p.profileId = 42; p.uniqueNick = "";
        p.profiles.push_back(a); p.profiles.push_back(b);
        return &p;
    }
    bool getProfileId(int& out) override { log_call("IProfileManager.getProfileId", {}); out = 42; return true; }
    bool getUniqueNick(std::string& out) override { log_call("IProfileManager.getUniqueNick", {}); out = "onlineNick"; return true; }
    bool isLoggedIn() override { log_call("IProfileManager.isLoggedIn", {}); return g_online != 0; }
    bool getNickSuggestions(std::vector<std::string>& out) override {
        log_call("IProfileManager.getNickSuggestions", {});
        out.clear(); out.push_back("alpha"); out.push_back("beta"); return true;
    }
    bool setProfileInformation(const ProfileInformation& v) override {
        log_call("IProfileManager.setProfileInformation", { dL({dW(v.profileId), dS(v.nick), dS(v.uniqueNick), dS(v.email), dS(v.firstName), dS(v.lastName), dS(v.country), dW(v.sex), dW(v.birthYear), dW(v.birthMonth), dW(v.birthDay)}) });
        return true;
    }
};
struct FakeLocalProfile : NullILocalProfileManager {
    LocalProfile lp;
    std::string last_nick;
    int getNumTimesLoggedIn() override { log_call("ILocalProfileManager.getNumTimesLoggedIn", {}); return 3; }
    std::string getNick() override { log_call("ILocalProfileManager.getNick", {}); return "localNick"; }
    bool createProfile(const std::string& name, const std::string& nick) override {
        log_call("ILocalProfileManager.createProfile", {dS(name), dS(nick)});
        return g_create != 0;
    }
    void setEmail(const std::string& v) override { log_call("ILocalProfileManager.setEmail", {dS(v)}); }
    void setGamespyNick(const std::string& v) override {
        log_call("ILocalProfileManager.setGamespyNick", {dS(v)});
        lp.gamespyNick = v; last_nick = v;
    }
    void setPassword(const std::string& v, bool enc) override { log_call("ILocalProfileManager.setPassword", {dS(v), dB(enc)}); }
    bool saveCurrentProfile() override {
        // setActivePlayer writes rec->gamespyNick directly instead of calling setGamespyNick; report
        // that write as the interface call the Blood host sees before the save, so the comparison
        // covers the nick that reaches the file. createOnlineAccount calls setGamespyNick itself.
        if (g_active_player_call) {
            log_call("ILocalProfileManager.setGamespyNick", {dS(lp.gamespyNick)});
            last_nick = lp.gamespyNick;
        }
        log_call("ILocalProfileManager.saveCurrentProfile", {});
        return true;
    }
    bool saveVoiceSettings() override { log_call("ILocalProfileManager.saveVoiceSettings", {}); return true; }
    LocalProfile* getCurrentProfile() override { log_call("ILocalProfileManager.getCurrentProfile", {}); return &lp; }
    void note_saved_nick() { last_nick = lp.gamespyNick; }
};
struct FakeTeam : NullIMenuTeamManager {
    MenuTeam teams[2];
    bool ready;
    FakeTeam() : ready(false) {}
    bool init() override {
        if (ready) return true;
        ready = true;
        const int ids[2] = {7, 3};
        const char* names[2] = {"US", "MEC"};
        const char* kitids[2] = {"kit_us", "kit_mec"};
        const char* huds[2] = {"Kit US", "Kit MEC"};
        for (int i = 0; i < 2; ++i) {
            teams[i].teamId = ids[i]; teams[i].index = i; teams[i].name = names[i];
            for (int j = 0; j < 3; ++j) {
                MenuKit k; k.index = j; k.templateName = std::string(kitids[i]) + "_" + char('0' + j); k.hudName = huds[i];
                MenuEquipment e0; e0.tweakFile = "t"; e0.templateName = "weapon_a"; e0.displayName = "Weapon A"; e0.description = "Desc A"; e0.stat70 = 11; e0.stat74 = 22; e0.stat78 = 33; e0.unlockLevel = 0; e0.itemIndex = 1; e0.equipmentType = 0;
                MenuEquipment e1; e1.tweakFile = "t"; e1.templateName = "unlock_x"; e1.displayName = "Unlock X"; e1.description = "Desc X"; e1.stat70 = 44; e1.stat74 = 55; e1.stat78 = 66; e1.unlockLevel = 1; e1.itemIndex = 2; e1.equipmentType = 1;
                k.equipment.push_back(e0); k.equipment.push_back(e1);
                teams[i].kits.push_back(k);
            }
        }
        return true;
    }
    int getTeamCount() override { log_call("IMenuTeamManager.getTeamCount", {}); init(); return 2; }
    MenuTeam* getTeam(unsigned index) override {
        log_call("IMenuTeamManager.getTeam", {dW(index)});
        init();
        return index < 2 ? &teams[index] : nullptr;
    }
    MenuTeam* findTeamById(int id) override {
        log_call("IMenuTeamManager.findTeamById", {dW(id)});
        init();
        if (id == 7) return &teams[0];
        if (id == 3) return &teams[1];
        return nullptr;
    }
    MenuEquipment* findEquipment(const std::string& name) override {
        log_call("IMenuTeamManager.findEquipment", {dS(name)});
        static MenuEquipment e;
        e = MenuEquipment();
        e.tweakFile = "t"; e.description = "Desc A";
        if (name == "weapon_a" || name == "Unlock X" || name == "unlock_x") {
            if (name == "Unlock X" || name == "unlock_x") {
                e.templateName = "unlock_x"; e.displayName = "Unlock X"; e.description = "Desc X";
                e.stat70 = 44; e.stat74 = 55; e.stat78 = 66; e.unlockLevel = 1; e.itemIndex = 2; e.equipmentType = 1;
            } else {
                e.templateName = "weapon_a"; e.displayName = "Weapon A";
                e.stat70 = 11; e.stat74 = 22; e.stat78 = 33; e.unlockLevel = 0; e.itemIndex = 1; e.equipmentType = 0;
            }
            return &e;
        }
        return nullptr;
    }
};
struct FakeUnlockInfo : NullIPlayerUnlockInfo {
    bool getItems(std::vector<Item>& out) override {
        log_call("IPlayerUnlockInfo.getItems", {});
        Item a; a.id = 11; a.kit = 0; a.name = "Unlock X"; a.description = "d";
        Item b; b.id = 22; b.kit = 1; b.name = "Other Y"; b.description = "d";
        out.clear(); out.push_back(a); out.push_back(b); return true;
    }
    bool getItemsByKit(unsigned kit, std::vector<Item>& out) override {
        log_call("IPlayerUnlockInfo.getItemsByKit", {dW(kit)});
        Item a; a.id = 11; a.kit = kit; a.name = "Unlock X"; a.description = "d";
        Item b; b.id = 22; b.kit = kit; b.name = "Other Y"; b.description = "d";
        out.clear(); out.push_back(a); out.push_back(b); return true;
    }
};
struct FakeUnlocks : NullIPlayerUnlocks {
    bool setUnlocks(int pid, int id) override {
        log_call("IPlayerUnlocks.setUnlocks", {dW(pid), dW(id)});
        return g_unlock != 0;
    }
};
struct FakeModInfo : NullIModInfo {
    const Map* getMapFromGameSpyId(int id) override {
        log_call("IModInfo.getMapFromGameSpyId", {dW(id)});
        static Map m;
        if (id == 5) { m.path = "map_path"; m.name = "Map Name"; m.gameSpyId = 5; return &m; }
        return nullptr;
    }
};
struct FakeSearch : NullISearchForPlayer {
    bool getPlayers(std::vector<Player>& out) override {
        log_call("ISearchForPlayer.getPlayers", {});
        Player a; a.profileId = 1; a.nick = "one"; a.score = 10;
        Player b; b.profileId = 2; b.nick = ""; b.score = 20;
        Player c; c.profileId = 3; c.nick = "three"; c.score = 30;
        out.clear(); out.push_back(a); out.push_back(b); out.push_back(c); return true;
    }
};
struct FakeGeneral : NullIGeneralSettings {
    bool getUseBots() const override { log_call("IGeneralSettings.getUseBots", {}); return true; }
    void setUseBots(bool v) override { log_call("IGeneralSettings.setUseBots", {dB(v)}); }
    void setBotSkill(float v) override { log_call("IGeneralSettings.setBotSkill", {dF(v)}); }
    void setMaxBotsIncludeHumans(bool v) override { log_call("IGeneralSettings.setMaxBotsIncludeHumans", {dB(v)}); }
    void setAutoReady(bool v) override { log_call("IGeneralSettings.setAutoReady", {dB(v)}); }
    bool getAutoReady() const override { log_call("IGeneralSettings.getAutoReady", {}); return true; }
    std::string getSortKey() const override { log_call("IGeneralSettings.getSortKey", {}); return "key"; }
    void setSortKey(std::string v) override { log_call("IGeneralSettings.setSortKey", {dS(v)}); }
    int getSortOrder() const override { log_call("IGeneralSettings.getSortOrder", {}); return -1; }
    void setSortOrder(int v) override { log_call("IGeneralSettings.setSortOrder", {dW(v)}); }
    int getNumRoundsPlayed() const override { log_call("IGeneralSettings.getNumRoundsPlayed", {}); return 12; }
    void setNumRoundsPlayed(int v) override { log_call("IGeneralSettings.setNumRoundsPlayed", {dW(v)}); }
    std::string getServerFilter() const override { log_call("IGeneralSettings.getServerFilter", {}); return "filt"; }
    void setServerFilter(std::string v) override { log_call("IGeneralSettings.setServerFilter", {dS(v)}); }
    float getHUDTransparency() const override { log_call("IGeneralSettings.getHUDTransparency", {}); return 128.0f; }
    void setHUDTransparency(float v) override { log_call("IGeneralSettings.setHUDTransparency", {dF(v)}); }
    GeneralSettingsRgba getCrosshairColor() const override { log_call("IGeneralSettings.getCrosshairColor", {}); return {255, 128, 0, 204}; }
    void setCrosshairColor(int r, int g, int b, int a) override { log_call("IGeneralSettings.setCrosshairColor", {dW(r), dW(g), dW(b), dW(a)}); }
    GeneralSettingsRgb getBuddytagColor() const override { log_call("IGeneralSettings.getBuddytagColor", {}); return {1, 2, 3}; }
    GeneralSettingsRgb getSquadtagColor() const override { log_call("IGeneralSettings.getSquadtagColor", {}); return {4, 5, 6}; }
    void setBuddytagColor(int r, int g, int b) override { log_call("IGeneralSettings.setBuddytagColor", {dW(r), dW(g), dW(b)}); }
    void setSquadtagColor(int r, int g, int b) override { log_call("IGeneralSettings.setSquadtagColor", {dW(r), dW(g), dW(b)}); }
    bool getMinimapRotate() const override { log_call("IGeneralSettings.getMinimapRotate", {}); return true; }
    void setMinimapRotate(bool v) override { log_call("IGeneralSettings.setMinimapRotate", {dB(v)}); }
    float getMinimapTransparency() const override { log_call("IGeneralSettings.getMinimapTransparency", {}); return 42.0f; }
    void setMinimapTransparency(float v) override { log_call("IGeneralSettings.setMinimapTransparency", {dF(v)}); }
    bool getViewIntroMovie() const override { log_call("IGeneralSettings.getViewIntroMovie", {}); return false; }
    void setViewIntroMovie(bool v) override { log_call("IGeneralSettings.setViewIntroMovie", {dB(v)}); }
    bool getOutOfVoting() const override { log_call("IGeneralSettings.getOutOfVoting", {}); return true; }
    void setOutOfVoting(bool v) override { log_call("IGeneralSettings.setOutOfVoting", {dB(v)}); }
    std::string getBFTVSaveDirectory() const override { log_call("IGeneralSettings.getBFTVSaveDirectory", {}); return "bf2tv"; }
    void setBFTVSaveDirectory(std::string v) override { log_call("IGeneralSettings.setBFTVSaveDirectory", {dS(v)}); }
    void setPlayedVOHelp(const std::string& v) override { log_call("IGeneralSettings.setPlayedVOHelp", {dS(v)}); }
    bool checkPlayedVOHelp(const std::string& v) const override { log_call("IGeneralSettings.checkPlayedVOHelp", {dS(v)}); return true; }
    bool getConfirmQuit() const override { log_call("IGeneralSettings.getConfirmQuit", {}); return false; }
    void setConfirmQuit(bool v) override { log_call("IGeneralSettings.setConfirmQuit", {dB(v)}); }
    float getMapIconAlphaTransparency() const override { log_call("IGeneralSettings.getMapIconAlphaTransparency", {}); return 200.0f; }
    void setMapIconAlphaTransparency(float v) override { log_call("IGeneralSettings.setMapIconAlphaTransparency", {dF(v)}); }
    int getMaxBots() const override { log_call("IGeneralSettings.getMaxBots", {}); return 16; }
    void setMaxBots(int v) override { log_call("IGeneralSettings.setMaxBots", {dW(v)}); }
    bool getMaxBotsIncludeHumans() const override { log_call("IGeneralSettings.getMaxBotsIncludeHumans", {}); return true; }
    float getBotSkill() const override { log_call("IGeneralSettings.getBotSkill", {}); return 0.75f; }
    bool getAllowPunkBuster() const override { log_call("IGeneralSettings.getAllowPunkBuster", {}); return true; }
    void setAllowPunkBuster(bool v) override { log_call("IGeneralSettings.setAllowPunkBuster", {dB(v)}); }
    bool getItemSelectionReverseItems() const override { log_call("IGeneralSettings.getItemSelectionReverseItems", {}); return false; }
    void setItemSelectionReverseItems(bool v) override { log_call("IGeneralSettings.setItemSelectionReverseItems", {dB(v)}); }
    bool getAutoReload() const override { log_call("IGeneralSettings.getAutoReload", {}); return true; }
    void setAutoReload(bool v) override { log_call("IGeneralSettings.setAutoReload", {dB(v)}); }
    float getCoopBotRatio() const override { log_call("IGeneralSettings.getCoopBotRatio", {}); return 0.5f; }
    int getCoopBotCount() const override { log_call("IGeneralSettings.getCoopBotCount", {}); return 6; }
    void setCoopBotCount(int v) override { log_call("IGeneralSettings.setCoopBotCount", {dW(v)}); }
    int getConnectionType() const override { log_call("IGeneralSettings.getConnectionType", {}); return 2; }
    void setConnectionType(int v) override { log_call("IGeneralSettings.setConnectionType", {dW(v)}); }
    void setCoopBotRatio(float v) override { log_call("IGeneralSettings.setCoopBotRatio", {dF(v)}); }
    GeneralServerEntry* findFavouriteServer(const std::string& a, int p) override { log_call("IGeneralSettings.findFavouriteServer", {dS(a), dW(p)}); return g_fav ? reinterpret_cast<GeneralServerEntry*>(1) : nullptr; }
    bool removeFavouriteServer(const std::string& a, int p) override { log_call("IGeneralSettings.removeFavouriteServer", {dS(a), dW(p)}); return true; }
    GeneralServerEntry* findServerHistory(const std::string& a, int p) override { log_call("IGeneralSettings.findServerHistory", {dS(a), dW(p)}); return g_hist ? reinterpret_cast<GeneralServerEntry*>(1) : nullptr; }
    bool removeServerHistory(const std::string& a, int p) override { log_call("IGeneralSettings.removeServerHistory", {dS(a), dW(p)}); return true; }
};
// SwiffPlayer.cpp casts the singleton to the final GeneralSettings class, whose inline overrides
// write its private fields directly. Define those out-of-line symbols here so the stand-in host
// observes the same three settings calls the Blood natives make through IGeneralSettings.
extern "C" bool gs_getUseBots(void*) asm("_ZNK4dice3hfe15GeneralSettings10getUseBotsEv");
extern "C" void gs_setUseBots(void*, bool) asm("_ZN4dice3hfe15GeneralSettings10setUseBotsEb");
extern "C" void gs_setMaxBotsIncludeHumans(void*, bool) asm("_ZN4dice3hfe15GeneralSettings23setMaxBotsIncludeHumansEb");
extern "C" void gs_setBotSkill(void*, float) asm("_ZN4dice3hfe15GeneralSettings11setBotSkillEf");
extern "C" bool gs_getUseBots(void*) { log_call("IGeneralSettings.getUseBots", {}); return true; }
extern "C" void gs_setUseBots(void*, bool v) { log_call("IGeneralSettings.setUseBots", {dB(v)}); }
extern "C" void gs_setMaxBotsIncludeHumans(void*, bool v) { log_call("IGeneralSettings.setMaxBotsIncludeHumans", {dB(v)}); }
extern "C" void gs_setBotSkill(void*, float v) { log_call("IGeneralSettings.setBotSkill", {dF(v)}); }

struct FakeControl : NullIControlSettings {
    std::string getActiveControlMapName() override { log_call("IControlSettings.getActiveControlMapName", {}); return "activeMap"; }
    bool selectControlMap(const std::string& n) override { log_call("IControlSettings.selectControlMap", {dS(n)}); return true; }
    float getMouseSensitivity() override { log_call("IControlSettings.getMouseSensitivity", {}); return 1.25f; }
    void setMouseSensitivity(float v) override { log_call("IControlSettings.setMouseSensitivity", {dF(v)}); }
    float getSlot48() override { log_call("IControlSettings.getSlot48", {}); return 1.0f; }
    void setSlot4C(float v) override { log_call("IControlSettings.setSlot4C", {dF(v)}); }
    float getSlot50() override { log_call("IControlSettings.getSlot50", {}); return 0.0f; }
    void setSlot54(float v) override { log_call("IControlSettings.setSlot54", {dF(v)}); }
    float getYawFactor() override { log_call("IControlSettings.getYawFactor", {}); return 2.0f; }
    void setYawFactor(float v) override { log_call("IControlSettings.setYawFactor", {dF(v)}); }
    float getPitchFactor() override { log_call("IControlSettings.getPitchFactor", {}); return 0.25f; }
    void setPitchFactor(float v) override { log_call("IControlSettings.setPitchFactor", {dF(v)}); }
    float getKeyboardSensitivity() override { log_call("IControlSettings.getKeyboardSensitivity", {}); return 0.5f; }
    void setKeyboardSensitivity(float v) override { log_call("IControlSettings.setKeyboardSensitivity", {dF(v)}); }
    bool getInvertMouse() override { log_call("IControlSettings.getInvertMouse", {}); return true; }
    void setInvertMouse(bool v) override { log_call("IControlSettings.setInvertMouse", {dB(v)}); }
    bool setDefaults() override { log_call("IControlSettings.setDefaults", {}); return true; }
    bool getBindingDescription(io::IControlMap* map, int input, bool alt, bool second, bool gameInput, std::string& key, std::wstring& text) override {
        log_call("IControlSettings.getBindingDescription", {"N", dW(input), dB(alt), dB(second), dB(gameInput)});
        const char* k = input == 0 ? "CONTROLLER_None" : (input == 1 ? "KEY_A" : "");
        key = k; std::wstring t = L"wide-text"; text = t; return true;
    }
};
static std::string dN() { return "N"; }
struct FakeAudio : NullIAudioSettings {
    bool getVoipEnabled() const override { log_call("IAudioSettings.getVoipEnabled", {}); return true; }
    void setVoipEnabled(bool v) override { log_call("IAudioSettings.setVoipEnabled", {dB(v)}); }
    float getVoipPlaybackVolume() const override { log_call("IAudioSettings.getVoipPlaybackVolume", {}); return 0.5f; }
    void setVoipPlaybackVolume(float v) override { log_call("IAudioSettings.setVoipPlaybackVolume", {dF(v)}); }
    float getVoipCaptureVolume() const override { log_call("IAudioSettings.getVoipCaptureVolume", {}); return 0.75f; }
    void setVoipCaptureVolume(float v) override { log_call("IAudioSettings.setVoipCaptureVolume", {dF(v)}); }
    float getVoipCaptureThreshold() const override { log_call("IAudioSettings.getVoipCaptureThreshold", {}); return 0.1f; }
    void setVoipCaptureThreshold(float v) override { log_call("IAudioSettings.setVoipCaptureThreshold", {dF(v)}); }
    bool getVoipBoostEnabled() const override { log_call("IAudioSettings.getVoipBoostEnabled", {}); return false; }
    void setVoipBoostEnabled(bool v) override { log_call("IAudioSettings.setVoipBoostEnabled", {dB(v)}); }
    float getEffectsVolume() const override { log_call("IAudioSettings.getEffectsVolume", {}); return 0.8f; }
    void setEffectsVolume(float v) override { log_call("IAudioSettings.setEffectsVolume", {dF(v)}); }
    float getMusicVolume() const override { log_call("IAudioSettings.getMusicVolume", {}); return 0.4f; }
    void setMusicVolume(float v) override { log_call("IAudioSettings.setMusicVolume", {dF(v)}); }
    float getHelpVoiceVolume() const override { log_call("IAudioSettings.getHelpVoiceVolume", {}); return 0.9f; }
    void setHelpVoiceVolume(float v) override { log_call("IAudioSettings.setHelpVoiceVolume", {dF(v)}); }
    bool getEnglishOnlyVoices() const override { log_call("IAudioSettings.getEnglishOnlyVoices", {}); return true; }
    void setEnglishOnlyVoices(bool v) override { log_call("IAudioSettings.setEnglishOnlyVoices", {dB(v)}); }
    bool getEnableEAX() const override { log_call("IAudioSettings.getEnableEAX", {}); return false; }
    void setEnableEAX(bool v) override { log_call("IAudioSettings.setEnableEAX", {dB(v)}); }
    bool hasChanges() override { log_call("IAudioSettings.hasChanges", {}); return g_online != 0; }
    bool apply(bool rep) override { log_call("IAudioSettings.apply", {dB(rep)}); return true; }
    bool hasEax() override { log_call("IAudioSettings.hasEax", {}); return true; }
    bool hasZenithBoard() override { log_call("IAudioSettings.hasZenithBoard", {}); return false; }
    int getStatus() override { log_call("IAudioSettings.getStatus", {}); return 1; }
    std::string getProvider() const override { log_call("IAudioSettings.getProvider", {}); return "prov"; }
    void setProvider(std::string v) override { log_call("IAudioSettings.setProvider", {dS(v)}); }
    std::string getSoundQuality() const override { log_call("IAudioSettings.getSoundQuality", {}); return "high"; }
    void setSoundQuality(std::string v) override { log_call("IAudioSettings.setSoundQuality", {dS(v)}); }
    void revertChanges() override { log_call("IAudioSettings.revertChanges", {}); }
    void setDefaults() override { log_call("IAudioSettings.setDefaults", {}); }
};
struct FakeClassManager : NullIClassManager {
    FakeHost host; FakeProfile profile; FakeLocalProfile local; FakeTeam team; FakeUnlockInfo unlockInfo; FakeUnlocks unlocks;
    FakeModInfo modInfo; FakeSearch search; FakeGeneral general; FakeControl control; FakeAudio audio;
    IBase* getSingleton(const std::string& name) override {
        if (name == "SwiffHost") return &host;
        if (name == "ProfileManager") return &profile;
        if (name == "LocalProfileManager") return &local;
        if (name == "MenuTeamManager") return &team;
        if (name == "PlayerUnlockInfo") return &unlockInfo;
        if (name == "ModInfo") return &modInfo;
        if (name == "GeneralSettings") return &general;
        if (name == "ControlSettings") return &control;
        if (name == "AudioSettings") return &audio;
        return nullptr;
    }
};
static FakeClassManager g_cm;
static ISwiffHost* ci_host(void*) { return &g_cm.host; }
struct SwiffStub { void** vtable; };
static void* g_vtable[64];
static SwiffStub g_stub = { g_vtable };
extern "C" void fn_as_profile_getCurrentRankId(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui27as_profile_getCurrentRankIdERKN7gameswf7fn_callE");
extern "C" void fn_as_profile_createOnlineAccount(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui30as_profile_createOnlineAccountERKN7gameswf7fn_callE");
extern "C" void fn_as_messagehandler_getLastType(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui29as_messagehandler_getLastTypeERKN7gameswf7fn_callE");
extern "C" void fn_as_messagehandler_getLastText(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui29as_messagehandler_getLastTextERKN7gameswf7fn_callE");
extern "C" void fn_as_messagehandler_getLastCode(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui29as_messagehandler_getLastCodeERKN7gameswf7fn_callE");
extern "C" void fn_as_messagehandler_removeLast(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui28as_messagehandler_removeLastERKN7gameswf7fn_callE");
extern "C" void fn_as_messagehandler_clear(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui23as_messagehandler_clearERKN7gameswf7fn_callE");
extern "C" void fn_as_messagehandler_enableMessageHandler(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui38as_messagehandler_enableMessageHandlerERKN7gameswf7fn_callE");
extern "C" void fn_as_messagehandler_raiseMessage(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui30as_messagehandler_raiseMessageERKN7gameswf7fn_callE");
extern "C" void fn_as_messagehandler_getPunkBusterMessage(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui38as_messagehandler_getPunkBusterMessageERKN7gameswf7fn_callE");
extern "C" void fn_as_profile_getActivePlayer(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui26as_profile_getActivePlayerERKN7gameswf7fn_callE");
extern "C" void fn_as_profile_getStatPlayerName(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui28as_profile_getStatPlayerNameERKN7gameswf7fn_callE");
extern "C" void fn_as_profile_setStatPlayer(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui24as_profile_setStatPlayerERKN7gameswf7fn_callE");
extern "C" void fn_as_profile_setActivePlayer(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui26as_profile_setActivePlayerERKN7gameswf7fn_callE");
extern "C" void fn_as_profile_getNumTimesLoggedIn(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui30as_profile_getNumTimesLoggedInERKN7gameswf7fn_callE");
extern "C" void fn_as_profile_getNumRanks(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui22as_profile_getNumRanksERKN7gameswf7fn_callE");
extern "C" void fn_as_profile_isMyProfile(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui22as_profile_isMyProfileERKN7gameswf7fn_callE");
extern "C" void fn_as_profile_getEquipmentName(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui27as_profile_getEquipmentNameERKN7gameswf7fn_callE");
extern "C" void fn_as_profile_getEquipmentDescription(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui34as_profile_getEquipmentDescriptionERKN7gameswf7fn_callE");
extern "C" void fn_as_multiplay_getBrowser(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui23as_multiplay_getBrowserERKN7gameswf7fn_callE");
extern "C" void fn_as_playerstats_getNumUnlockableItems(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_playerstats_getNumUnlockableItemsERKN7gameswf7fn_callE");
extern "C" void fn_as_playerstats_getRankNotification(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui34as_playerstats_getRankNotificationERKN7gameswf7fn_callE");
extern "C" void fn_as_playerstats_getFavouriteName(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_playerstats_getFavouriteNameERKN7gameswf7fn_callE");
extern "C" void fn_as_playerstats_getFavouriteId(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui29as_playerstats_getFavouriteIdERKN7gameswf7fn_callE");
extern "C" void fn_as_playerstats_getFavouriteTime(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_playerstats_getFavouriteTimeERKN7gameswf7fn_callE");
extern "C" void fn_as_general_setEquipmentIndex(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui28as_general_setEquipmentIndexERKN7gameswf7fn_callE");
extern "C" void fn_as_profile_setSelectedEquipment(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_profile_setSelectedEquipmentERKN7gameswf7fn_callE");
extern "C" void fn_as_profile_setSelectedUnlockEquipment(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui37as_profile_setSelectedUnlockEquipmentERKN7gameswf7fn_callE");
extern "C" void fn_as_playerstats_selectFirstUnlock(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui32as_playerstats_selectFirstUnlockERKN7gameswf7fn_callE");
extern "C" void fn_as_playerstats_selectUnlock(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui27as_playerstats_selectUnlockERKN7gameswf7fn_callE");
extern "C" void fn_as_playerstats_unlock(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui21as_playerstats_unlockERKN7gameswf7fn_callE");
extern "C" void fn_as_playerstats_clearRankNotification(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_playerstats_clearRankNotificationERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setBotSkill(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui30as_generalsettings_setBotSkillERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setUseBots(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui29as_generalsettings_setUseBotsERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setMaxBotsIncludeHumans(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui42as_generalsettings_setMaxBotsIncludeHumansERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setAutoReady(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_generalsettings_setAutoReadyERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getAutoReady(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_generalsettings_getAutoReadyERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getSortKey(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui29as_generalsettings_getSortKeyERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setSortKey(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui29as_generalsettings_setSortKeyERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getSortOrder(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_generalsettings_getSortOrderERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setSortOrder(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_generalsettings_setSortOrderERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getNumRoundsPlayed(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui37as_generalsettings_getNumRoundsPlayedERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setNumRoundsPlayed(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui37as_generalsettings_setNumRoundsPlayedERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getServerFilter(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui34as_generalsettings_getServerFilterERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setServerFilter(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui34as_generalsettings_setServerFilterERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getHUDTransparency(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui37as_generalsettings_getHUDTransparencyERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setHUDTransparency(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui37as_generalsettings_setHUDTransparencyERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getCrosshairColor(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_generalsettings_getCrosshairColorERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setCrosshairColor(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_generalsettings_setCrosshairColorERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getBuddytagColor(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui35as_generalsettings_getBuddytagColorERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getSquadtagColor(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui35as_generalsettings_getSquadtagColorERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setBuddytagColor(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui35as_generalsettings_setBuddytagColorERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setSquadtagColor(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui35as_generalsettings_setSquadtagColorERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getMinimapRotate(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui35as_generalsettings_getMinimapRotateERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setMinimapRotate(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui35as_generalsettings_setMinimapRotateERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getMinimapTransparency(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui41as_generalsettings_getMinimapTransparencyERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setMinimapTransparency(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui41as_generalsettings_setMinimapTransparencyERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getViewIntroMovie(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_generalsettings_getViewIntroMovieERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setViewIntroMovie(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_generalsettings_setViewIntroMovieERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getOutOfVoting(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui33as_generalsettings_getOutOfVotingERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setOutOfVoting(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui33as_generalsettings_setOutOfVotingERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getBFTVSaveDirectory(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui39as_generalsettings_getBFTVSaveDirectoryERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setBFTVSaveDirectory(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui39as_generalsettings_setBFTVSaveDirectoryERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setPlayedVOHelp(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui34as_generalsettings_setPlayedVOHelpERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_checkPlayedVOHelp(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_generalsettings_checkPlayedVOHelpERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getConfirmQuit(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui33as_generalsettings_getConfirmQuitERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setConfirmQuit(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui33as_generalsettings_setConfirmQuitERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getMapIconTransparency(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui41as_generalsettings_getMapIconTransparencyERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setMapIconTransparency(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui41as_generalsettings_setMapIconTransparencyERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getUseBots(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui29as_generalsettings_getUseBotsERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getMaxBots(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui29as_generalsettings_getMaxBotsERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setMaxBots(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui29as_generalsettings_setMaxBotsERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getMaxBotsIncludeHumans(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui42as_generalsettings_getMaxBotsIncludeHumansERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getBotSkill(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui30as_generalsettings_getBotSkillERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getAllowPunkBuster(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui37as_generalsettings_getAllowPunkBusterERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setAllowPunkBuster(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui37as_generalsettings_setAllowPunkBusterERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getItemSelectionReverseItems(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui47as_generalsettings_getItemSelectionReverseItemsERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setItemSelectionReverseItems(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui47as_generalsettings_setItemSelectionReverseItemsERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getAutoReload(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui32as_generalsettings_getAutoReloadERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setAutoReload(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui32as_generalsettings_setAutoReloadERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getCoopBotRatio(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui34as_generalsettings_getCoopBotRatioERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getCoopBotCount(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui34as_generalsettings_getCoopBotCountERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setCoopBotCount(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui34as_generalsettings_setCoopBotCountERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_getConnectionType(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_generalsettings_getConnectionTypeERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setConnectionType(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_generalsettings_setConnectionTypeERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_setCoopBotRatio(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui34as_generalsettings_setCoopBotRatioERKN7gameswf7fn_callE");
extern "C" void fn_as_generalsettings_removeServer(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_generalsettings_removeServerERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_getMouseSensitivity(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui38as_controlsettings_getMouseSensitivityERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_setMouseSensitivity(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui38as_controlsettings_setMouseSensitivityERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_getMouseSensitivityMultiplier(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui48as_controlsettings_getMouseSensitivityMultiplierERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_setMouseSensitivityMultiplier(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui48as_controlsettings_setMouseSensitivityMultiplierERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_getMouseSmoothing(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_controlsettings_getMouseSmoothingERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_setMouseSmoothing(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_controlsettings_setMouseSmoothingERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_getMouseYAWFactor(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_controlsettings_getMouseYAWFactorERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_setMouseYAWFactor(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_controlsettings_setMouseYAWFactorERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_getMousePITCHFactor(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui38as_controlsettings_getMousePITCHFactorERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_setMousePITCHFactor(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui38as_controlsettings_setMousePITCHFactorERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_getKeyboardSensitivity(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui41as_controlsettings_getKeyboardSensitivityERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_setKeyboardSensitivity(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui41as_controlsettings_setKeyboardSensitivityERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_getInvertMouse(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui33as_controlsettings_getInvertMouseERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_setInvertMouse(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui33as_controlsettings_setInvertMouseERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_setActiveControlMap(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui38as_controlsettings_setActiveControlMapERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_getActiveControlMap(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui38as_controlsettings_getActiveControlMapERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_resetDefault(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_controlsettings_resetDefaultERKN7gameswf7fn_callE");
extern "C" void fn_as_controlsettings_getMappedString(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui34as_controlsettings_getMappedStringERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getVoipEnabled(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_audiosettings_getVoipEnabledERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setVoipEnabled(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_audiosettings_setVoipEnabledERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getVoipPlaybackVolume(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui38as_audiosettings_getVoipPlaybackVolumeERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setVoipPlaybackVolume(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui38as_audiosettings_setVoipPlaybackVolumeERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getVoipCaptureVolume(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui37as_audiosettings_getVoipCaptureVolumeERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setVoipCaptureVolume(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui37as_audiosettings_setVoipCaptureVolumeERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getVoipCaptureThreshold(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui40as_audiosettings_getVoipCaptureThresholdERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setVoipCaptureThreshold(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui40as_audiosettings_setVoipCaptureThresholdERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getVoipBoostEnabled(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_audiosettings_getVoipBoostEnabledERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setVoipBoostEnabled(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_audiosettings_setVoipBoostEnabledERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getEffectsVolume(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui33as_audiosettings_getEffectsVolumeERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setEffectsVolume(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui33as_audiosettings_setEffectsVolumeERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getMusicVolume(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_audiosettings_getMusicVolumeERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setMusicVolume(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_audiosettings_setMusicVolumeERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getVoiceOverVolume(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui35as_audiosettings_getVoiceOverVolumeERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setVoiceOverVolume(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui35as_audiosettings_setVoiceOverVolumeERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getEnglishOnlyVoices(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui37as_audiosettings_getEnglishOnlyVoicesERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setEnglishOnlyVoices(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui37as_audiosettings_setEnglishOnlyVoicesERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getEnableEAX(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui29as_audiosettings_getEnableEAXERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setEnableEAX(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui29as_audiosettings_setEnableEAXERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_canApply(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui25as_audiosettings_canApplyERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_hasEax(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui23as_audiosettings_hasEaxERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_hasZenithBoard(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_audiosettings_hasZenithBoardERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_isInCriticalState(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui34as_audiosettings_isInCriticalStateERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getProvider(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui28as_audiosettings_getProviderERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getSoundQuality(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui32as_audiosettings_getSoundQualityERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setProvider(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui28as_audiosettings_setProviderERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setSoundQuality(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui32as_audiosettings_setSoundQualityERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getSelectedProvider(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui36as_audiosettings_getSelectedProviderERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getSelectedSoundQuality(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui40as_audiosettings_getSelectedSoundQualityERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getNumberOfVoices(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui34as_audiosettings_getNumberOfVoicesERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getSoundDetail(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_audiosettings_getSoundDetailERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getSelectedNumVoices(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui37as_audiosettings_getSelectedNumVoicesERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getSelectedSoundDetail(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui39as_audiosettings_getSelectedSoundDetailERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setNumberOfVoices(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui34as_audiosettings_setNumberOfVoicesERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_setSoundDetail(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui31as_audiosettings_setSoundDetailERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_getSelectedLeaderboardCategoryId(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui49as_audiosettings_getSelectedLeaderboardCategoryIdERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_cancel(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui23as_audiosettings_cancelERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_apply(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui22as_audiosettings_applyERKN7gameswf7fn_callE");
extern "C" void fn_as_audiosettings_reset(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui22as_audiosettings_resetERKN7gameswf7fn_callE");
extern "C" void fn_as_general_getListEntries(const gameswf::fn_call&) asm("_ZN4dice3hfe2ui12_GLOBAL__N_1L25as_general_getListEntriesERKN7gameswf7fn_callE");
static void call_by_name(const char* name, const gameswf::fn_call& fn) {
  if (std::strcmp(name, "bf2.Profile.getCurrentRankId") == 0) { fn_as_profile_getCurrentRankId(fn); return; }
  if (std::strcmp(name, "bf2.Profile.createOnlineAccount") == 0) { fn_as_profile_createOnlineAccount(fn); return; }
  if (std::strcmp(name, "MessageHandler.getLastType") == 0) { fn_as_messagehandler_getLastType(fn); return; }
  if (std::strcmp(name, "MessageHandler.getLastText") == 0) { fn_as_messagehandler_getLastText(fn); return; }
  if (std::strcmp(name, "MessageHandler.getLastCode") == 0) { fn_as_messagehandler_getLastCode(fn); return; }
  if (std::strcmp(name, "MessageHandler.removeLast") == 0) { fn_as_messagehandler_removeLast(fn); return; }
  if (std::strcmp(name, "MessageHandler.clear") == 0) { fn_as_messagehandler_clear(fn); return; }
  if (std::strcmp(name, "MessageHandler.enableMessageHandler") == 0) { fn_as_messagehandler_enableMessageHandler(fn); return; }
  if (std::strcmp(name, "MessageHandler.raiseMessage") == 0) { fn_as_messagehandler_raiseMessage(fn); return; }
  if (std::strcmp(name, "MessageHandler.getPunkBusterMessage") == 0) { fn_as_messagehandler_getPunkBusterMessage(fn); return; }
  if (std::strcmp(name, "bf2.Profile.getActivePlayer") == 0) { fn_as_profile_getActivePlayer(fn); return; }
  if (std::strcmp(name, "bf2.Profile.getStatPlayerName") == 0) { fn_as_profile_getStatPlayerName(fn); return; }
  if (std::strcmp(name, "bf2.Profile.setStatPlayer") == 0) { fn_as_profile_setStatPlayer(fn); return; }
  if (std::strcmp(name, "bf2.Profile.setActivePlayer") == 0) { fn_as_profile_setActivePlayer(fn); return; }
  if (std::strcmp(name, "bf2.Profile.getNumTimesLoggedIn") == 0) { fn_as_profile_getNumTimesLoggedIn(fn); return; }
  if (std::strcmp(name, "bf2.Profile.getNumRanks") == 0) { fn_as_profile_getNumRanks(fn); return; }
  if (std::strcmp(name, "bf2.Profile.isMyProfile") == 0) { fn_as_profile_isMyProfile(fn); return; }
  if (std::strcmp(name, "bf2.Profile.getEquipmentName") == 0) { fn_as_profile_getEquipmentName(fn); return; }
  if (std::strcmp(name, "bf2.Profile.getEquipmentDescription") == 0) { fn_as_profile_getEquipmentDescription(fn); return; }
  if (std::strcmp(name, "bf2.Multiplay.getBrowser") == 0) { fn_as_multiplay_getBrowser(fn); return; }
  if (std::strcmp(name, "bf2.PlayerStats.getNumUnlockableItems") == 0) { fn_as_playerstats_getNumUnlockableItems(fn); return; }
  if (std::strcmp(name, "bf2.PlayerStats.getRankNotification") == 0) { fn_as_playerstats_getRankNotification(fn); return; }
  if (std::strcmp(name, "bf2.PlayerStats.getFavouriteName") == 0) { fn_as_playerstats_getFavouriteName(fn); return; }
  if (std::strcmp(name, "bf2.PlayerStats.getFavouriteId") == 0) { fn_as_playerstats_getFavouriteId(fn); return; }
  if (std::strcmp(name, "bf2.PlayerStats.getFavouriteTime") == 0) { fn_as_playerstats_getFavouriteTime(fn); return; }
  if (std::strcmp(name, "General.setEquipmentIndex") == 0) { fn_as_general_setEquipmentIndex(fn); return; }
  if (std::strcmp(name, "bf2.Profile.setSelectedEquipment") == 0) { fn_as_profile_setSelectedEquipment(fn); return; }
  if (std::strcmp(name, "bf2.Profile.setSelectedUnlockEquipment") == 0) { fn_as_profile_setSelectedUnlockEquipment(fn); return; }
  if (std::strcmp(name, "bf2.PlayerStats.selectFirstUnlock") == 0) { fn_as_playerstats_selectFirstUnlock(fn); return; }
  if (std::strcmp(name, "bf2.PlayerStats.selectUnlock") == 0) { fn_as_playerstats_selectUnlock(fn); return; }
  if (std::strcmp(name, "bf2.PlayerStats.unlock") == 0) { fn_as_playerstats_unlock(fn); return; }
  if (std::strcmp(name, "bf2.PlayerStats.clearRankNotification") == 0) { fn_as_playerstats_clearRankNotification(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setBotSkill") == 0) { fn_as_generalsettings_setBotSkill(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setUseBots") == 0) { fn_as_generalsettings_setUseBots(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setMaxBotsIncludeHumans") == 0) { fn_as_generalsettings_setMaxBotsIncludeHumans(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setAutoReady") == 0) { fn_as_generalsettings_setAutoReady(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getAutoReady") == 0) { fn_as_generalsettings_getAutoReady(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getSortKey") == 0) { fn_as_generalsettings_getSortKey(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setSortKey") == 0) { fn_as_generalsettings_setSortKey(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getSortOrder") == 0) { fn_as_generalsettings_getSortOrder(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setSortOrder") == 0) { fn_as_generalsettings_setSortOrder(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getNumRoundsPlayed") == 0) { fn_as_generalsettings_getNumRoundsPlayed(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setNumRoundsPlayed") == 0) { fn_as_generalsettings_setNumRoundsPlayed(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getServerFilter") == 0) { fn_as_generalsettings_getServerFilter(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setServerFilter") == 0) { fn_as_generalsettings_setServerFilter(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getHUDTransparency") == 0) { fn_as_generalsettings_getHUDTransparency(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setHUDTransparency") == 0) { fn_as_generalsettings_setHUDTransparency(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getCrosshairColor") == 0) { fn_as_generalsettings_getCrosshairColor(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setCrosshairColor") == 0) { fn_as_generalsettings_setCrosshairColor(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getBuddytagColor") == 0) { fn_as_generalsettings_getBuddytagColor(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getSquadtagColor") == 0) { fn_as_generalsettings_getSquadtagColor(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setBuddytagColor") == 0) { fn_as_generalsettings_setBuddytagColor(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setSquadtagColor") == 0) { fn_as_generalsettings_setSquadtagColor(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getMinimapRotate") == 0) { fn_as_generalsettings_getMinimapRotate(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setMinimapRotate") == 0) { fn_as_generalsettings_setMinimapRotate(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getMinimapTransparency") == 0) { fn_as_generalsettings_getMinimapTransparency(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setMinimapTransparency") == 0) { fn_as_generalsettings_setMinimapTransparency(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getViewIntroMovie") == 0) { fn_as_generalsettings_getViewIntroMovie(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setViewIntroMovie") == 0) { fn_as_generalsettings_setViewIntroMovie(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getOutOfVoting") == 0) { fn_as_generalsettings_getOutOfVoting(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setOutOfVoting") == 0) { fn_as_generalsettings_setOutOfVoting(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getBFTVSaveDirectory") == 0) { fn_as_generalsettings_getBFTVSaveDirectory(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setBFTVSaveDirectory") == 0) { fn_as_generalsettings_setBFTVSaveDirectory(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setPlayedVOHelp") == 0) { fn_as_generalsettings_setPlayedVOHelp(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.checkPlayedVOHelp") == 0) { fn_as_generalsettings_checkPlayedVOHelp(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getConfirmQuit") == 0) { fn_as_generalsettings_getConfirmQuit(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setConfirmQuit") == 0) { fn_as_generalsettings_setConfirmQuit(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getMapIconTransparency") == 0) { fn_as_generalsettings_getMapIconTransparency(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setMapIconTransparency") == 0) { fn_as_generalsettings_setMapIconTransparency(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getUseBots") == 0) { fn_as_generalsettings_getUseBots(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getMaxBots") == 0) { fn_as_generalsettings_getMaxBots(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setMaxBots") == 0) { fn_as_generalsettings_setMaxBots(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getMaxBotsIncludeHumans") == 0) { fn_as_generalsettings_getMaxBotsIncludeHumans(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getBotSkill") == 0) { fn_as_generalsettings_getBotSkill(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getAllowPunkBuster") == 0) { fn_as_generalsettings_getAllowPunkBuster(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setAllowPunkBuster") == 0) { fn_as_generalsettings_setAllowPunkBuster(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getItemSelectionReverseItems") == 0) { fn_as_generalsettings_getItemSelectionReverseItems(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setItemSelectionReverseItems") == 0) { fn_as_generalsettings_setItemSelectionReverseItems(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getAutoReload") == 0) { fn_as_generalsettings_getAutoReload(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setAutoReload") == 0) { fn_as_generalsettings_setAutoReload(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getCoopBotRatio") == 0) { fn_as_generalsettings_getCoopBotRatio(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getCoopBotCount") == 0) { fn_as_generalsettings_getCoopBotCount(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setCoopBotCount") == 0) { fn_as_generalsettings_setCoopBotCount(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.getConnectionType") == 0) { fn_as_generalsettings_getConnectionType(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setConnectionType") == 0) { fn_as_generalsettings_setConnectionType(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.setCoopBotRatio") == 0) { fn_as_generalsettings_setCoopBotRatio(fn); return; }
  if (std::strcmp(name, "bf2.GeneralSettings.removeServer") == 0) { fn_as_generalsettings_removeServer(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.getMouseSensitivity") == 0) { fn_as_controlsettings_getMouseSensitivity(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.setMouseSensitivity") == 0) { fn_as_controlsettings_setMouseSensitivity(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.getMouseSensitivityMultiplier") == 0) { fn_as_controlsettings_getMouseSensitivityMultiplier(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.setMouseSensitivityMultiplier") == 0) { fn_as_controlsettings_setMouseSensitivityMultiplier(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.getMouseSmoothing") == 0) { fn_as_controlsettings_getMouseSmoothing(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.setMouseSmoothing") == 0) { fn_as_controlsettings_setMouseSmoothing(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.getMouseYAWFactor") == 0) { fn_as_controlsettings_getMouseYAWFactor(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.setMouseYAWFactor") == 0) { fn_as_controlsettings_setMouseYAWFactor(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.getMousePITCHFactor") == 0) { fn_as_controlsettings_getMousePITCHFactor(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.setMousePITCHFactor") == 0) { fn_as_controlsettings_setMousePITCHFactor(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.getKeyboardSensitivity") == 0) { fn_as_controlsettings_getKeyboardSensitivity(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.setKeyboardSensitivity") == 0) { fn_as_controlsettings_setKeyboardSensitivity(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.getInvertMouse") == 0) { fn_as_controlsettings_getInvertMouse(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.setInvertMouse") == 0) { fn_as_controlsettings_setInvertMouse(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.setActiveControlMap") == 0) { fn_as_controlsettings_setActiveControlMap(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.getActiveControlMap") == 0) { fn_as_controlsettings_getActiveControlMap(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.resetDefault") == 0) { fn_as_controlsettings_resetDefault(fn); return; }
  if (std::strcmp(name, "bf2.ControlSettings.getMappedString") == 0) { fn_as_controlsettings_getMappedString(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getVoipEnabled") == 0) { fn_as_audiosettings_getVoipEnabled(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setVoipEnabled") == 0) { fn_as_audiosettings_setVoipEnabled(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getVoipPlaybackVolume") == 0) { fn_as_audiosettings_getVoipPlaybackVolume(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setVoipPlaybackVolume") == 0) { fn_as_audiosettings_setVoipPlaybackVolume(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getVoipCaptureVolume") == 0) { fn_as_audiosettings_getVoipCaptureVolume(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setVoipCaptureVolume") == 0) { fn_as_audiosettings_setVoipCaptureVolume(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getVoipCaptureThreshold") == 0) { fn_as_audiosettings_getVoipCaptureThreshold(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setVoipCaptureThreshold") == 0) { fn_as_audiosettings_setVoipCaptureThreshold(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getVoipBoostEnabled") == 0) { fn_as_audiosettings_getVoipBoostEnabled(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setVoipBoostEnabled") == 0) { fn_as_audiosettings_setVoipBoostEnabled(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getEffectsVolume") == 0) { fn_as_audiosettings_getEffectsVolume(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setEffectsVolume") == 0) { fn_as_audiosettings_setEffectsVolume(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getMusicVolume") == 0) { fn_as_audiosettings_getMusicVolume(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setMusicVolume") == 0) { fn_as_audiosettings_setMusicVolume(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getVoiceOverVolume") == 0) { fn_as_audiosettings_getVoiceOverVolume(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setVoiceOverVolume") == 0) { fn_as_audiosettings_setVoiceOverVolume(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getEnglishOnlyVoices") == 0) { fn_as_audiosettings_getEnglishOnlyVoices(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setEnglishOnlyVoices") == 0) { fn_as_audiosettings_setEnglishOnlyVoices(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getEnableEAX") == 0) { fn_as_audiosettings_getEnableEAX(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setEnableEAX") == 0) { fn_as_audiosettings_setEnableEAX(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.canApply") == 0) { fn_as_audiosettings_canApply(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.hasEax") == 0) { fn_as_audiosettings_hasEax(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.hasZenithBoard") == 0) { fn_as_audiosettings_hasZenithBoard(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.isInCriticalState") == 0) { fn_as_audiosettings_isInCriticalState(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getProvider") == 0) { fn_as_audiosettings_getProvider(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getSoundQuality") == 0) { fn_as_audiosettings_getSoundQuality(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setProvider") == 0) { fn_as_audiosettings_setProvider(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setSoundQuality") == 0) { fn_as_audiosettings_setSoundQuality(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getSelectedProvider") == 0) { fn_as_audiosettings_getSelectedProvider(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getSelectedSoundQuality") == 0) { fn_as_audiosettings_getSelectedSoundQuality(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getNumberOfVoices") == 0) { fn_as_audiosettings_getNumberOfVoices(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getSoundDetail") == 0) { fn_as_audiosettings_getSoundDetail(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getSelectedNumVoices") == 0) { fn_as_audiosettings_getSelectedNumVoices(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getSelectedSoundDetail") == 0) { fn_as_audiosettings_getSelectedSoundDetail(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setNumberOfVoices") == 0) { fn_as_audiosettings_setNumberOfVoices(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.setSoundDetail") == 0) { fn_as_audiosettings_setSoundDetail(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.getSelectedLeaderboardCategoryId") == 0) { fn_as_audiosettings_getSelectedLeaderboardCategoryId(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.cancel") == 0) { fn_as_audiosettings_cancel(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.apply") == 0) { fn_as_audiosettings_apply(fn); return; }
  if (std::strcmp(name, "bf2.AudioSettings.reset") == 0) { fn_as_audiosettings_reset(fn); return; }
  if (std::strcmp(name, "General.getListEntries") == 0) { fn_as_general_getListEntries(fn); return; }
  std::fprintf(stderr, "unknown function %s\n", name); std::exit(3);
}
extern "C" time_t __wrap_time(time_t* t) {
    const time_t fixed = 1800000000; // 2027-01-15 UTC, the same fixed clock the Blood host answers
    if (t) *t = fixed;
    if (g_birth_year_query) log_call("ISwiffHost.getCurrentYear", {});
    return fixed;
}

static std::string enc_inner(const gameswf::as_value& v) {
    switch (v.m_type) {
    case gameswf::as_value::UNDEFINED: return "U";
    case gameswf::as_value::NULLTYPE: return "0";
    case gameswf::as_value::BOOLEAN: return std::string("B:") + (v.to_bool() ? "1" : "0");
    case gameswf::as_value::NUMBER: { char b[64]; std::snprintf(b, sizeof b, "%.17g", v.to_number()); return std::string("F:") + b; }
    case gameswf::as_value::STRING: return "T:\"" + esc(v.to_string()) + "\"";
    case gameswf::as_value::OBJECT: {
        gameswf::as_object_interface* o = v.to_object();
        if (!o) return "O:null";
        const char* n = o->get_text_value();
        const unsigned short* w = o->get_wide_text_value();
        if (n || w) {
            std::string ww;
            if (w) for (; *w; ++w) ww += (*w < 128) ? (char)*w : '?';
            return "S:\"" + esc(n ? n : "") + "\"|\"" + esc(ww) + "\"";
        }
        gameswf::as_object* oa = o->cast_to_as_object();
        if (oa && std::string(typeid(*oa).name()).find("as_array_object") != std::string::npos) {
            const array<gameswf::as_value>& elems = gameswf::array_object_values(o);
            std::string out = "A:[";
            for (int i = 0; i < elems.size(); ++i) { if (i) out += ","; out += enc_inner(elems[i]); }
            out += "]";
            return out;
        }
        if (oa && !oa->m_members.is_empty()) {
            std::vector<std::pair<std::string, std::string>> fields;
            for (auto it = oa->m_members.begin(); it != oa->m_members.end(); ++it) {
                tu_stringi key = it.get_key();
                gameswf::as_member member = it.get_value();
                fields.push_back(std::make_pair(std::string(key.c_str()), enc_inner(member.get_member_value())));
            }
            std::sort(fields.begin(), fields.end(), [](const std::pair<std::string, std::string>& a, const std::pair<std::string, std::string>& b) { return a.first < b.first; });
            std::string out = "O{";
            for (size_t i = 0; i < fields.size(); ++i) { if (i) out += ","; out += fields[i].first + "=" + fields[i].second; }
            out += "}";
            return out;
        }
        return "O:?";
    }
    default: return "?";
    }
}
static std::string enc_value(const gameswf::as_value& v) {
    switch (v.m_type) {
    case gameswf::as_value::UNDEFINED: return "R:U";
    case gameswf::as_value::NULLTYPE: return "R:0";
    case gameswf::as_value::BOOLEAN: return std::string("R:B:") + (v.to_bool() ? "1" : "0");
    case gameswf::as_value::NUMBER: { char b[64]; std::snprintf(b, sizeof b, "R:N:%.17g", v.to_number()); return b; }
    case gameswf::as_value::STRING: return "R:T:\"" + esc(v.to_string()) + "\"";
    case gameswf::as_value::OBJECT: return "R:" + enc_inner(v);
    default: return "R:?";
    }
}
int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: oracle SCRIPT\n"); return 2; }
    dice::hfe::classManager = &g_cm;
    g_host = &g_cm.host;
    g_p_unlocks = &g_cm.unlocks;
    g_p_unlock_info = &g_cm.unlockInfo;
    g_p_mod_info = &g_cm.modInfo;
    g_p_search = &g_cm.search;
    g_p_team = &g_cm.team;
    for (int i = 0; i < 64; ++i) g_vtable[i] = (void*)ci_host;
    g_vtable[23] = (void*)ci_host; // +0xB8
    g_swiff_player_raw = &g_stub;
    std::ifstream in(argv[1]);
    if (!in) { std::fprintf(stderr, "no script\n"); return 2; }
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        std::string cmd; ss >> cmd;
        if (cmd == "set") {
            std::string k; int v; ss >> k >> v;
            if (k == "disc") g_disc = v; else if (k == "online") g_online = v; else if (k == "create") g_create = v;
            else if (k == "select") g_select = v; else if (k == "unlock") g_unlock = v; else if (k == "fav") g_fav = v;
            else if (k == "hist") g_hist = v; else if (k == "mods") g_mods = v; else if (k == "mod_at") g_mod_at = v;
            continue;
        }
        if (cmd != "call") continue;
        std::string path; ss >> path;
        std::vector<std::string> toks; std::string t;
        while (ss >> t) toks.push_back(t);
        g_out.clear();
        gameswf::as_environment env;
        // push args reversed as encoded strings? Need original values.
        // Re-parse tokens directly: prefix t:/n:/w:/f:
        // We store typed values to push.
        std::vector<gameswf::as_value> vals;
        for (auto& tok : toks) {
            if (tok.rfind("t:", 0) == 0) { std::string s = tok.substr(2); std::string u; for (size_t i=0;i<s.size();++i){ if (s[i]=='~') u += ' '; else if(s[i]=='\\'&&i+1<s.size()&&(s[i+1]=='n'||s[i+1]=='t')){u += s[++i]=='n'?'\n':'\t';} else u+=s[i]; } vals.push_back(gameswf::as_value(u.c_str())); }
            else if (tok.rfind("n:", 0) == 0) vals.push_back(gameswf::as_value(std::atof(tok.substr(2).c_str())));
            else if (tok.rfind("w:", 0) == 0) vals.push_back(gameswf::as_value((int)std::strtol(tok.substr(2).c_str(), 0, 10)));
            else if (tok.rfind("f:", 0) == 0) vals.push_back(gameswf::as_value(std::atoi(tok.substr(2).c_str()) != 0));
        }
        int n = (int)vals.size();
        for (int i = n - 1; i >= 0; --i) env.push_val(vals[i]);
        gameswf::as_value result;
        gameswf::fn_call fn(&result, 0, &env, n, n ? n - 1 : 0);
        std::string clean_path = path.rfind("dice.", 0) == 0 ? path.substr(5) : path;
        g_birth_year_query = clean_path == "General.getListEntries" && !toks.empty() && toks[0].rfind("t:dateOfBirth", 0) == 0;
        g_active_player_call = clean_path == "bf2.Profile.setActivePlayer";
        call_by_name(clean_path.c_str(), fn);
        g_birth_year_query = false;
        g_active_player_call = false;
        std::printf("RESULT %s\n", enc_value(result).c_str());
        std::fputs(g_out.c_str(), stdout);
    }
    return 0;
}namespace dice { namespace hfe { OnlineProfile::OnlineProfile() {} LocalProfile::LocalProfile() {} } }
