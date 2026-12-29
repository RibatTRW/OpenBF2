// [TEMP] C++ oracle for the F4 menu natives: calls the real recovered SwiffPlayer functions with
// stand-in interfaces and prints the same call trace the Blood check program prints.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include "f4_stubs.h"
#include "Core/ClassManager.h"
#include "Core/BuildConfig.h"
#include "Core/SettingsRepostitory.h"
#include "Menu/ISwiffHost.h"
#include "External/gameswf/SwiffPlayer/SwiffPlayer.h"
#include "External/gameswf/gameswf_action.h"
#include "Tests/SwiffHostStandIn.h"
#include "Tests/GeneralSettingsStandIn.h"

namespace dice { namespace hfe {
ClassManager* classManager = nullptr;
namespace ui {
void as_profile_getSprint(const gameswf::fn_call&);
void as_multiplay_addFavourite(const gameswf::fn_call&);
void as_multiplay_removeFavourite(const gameswf::fn_call&);
void as_multiplay_addHistoryToFavourites(const gameswf::fn_call&);
void as_multiplay_addFavouriteServer(const gameswf::fn_call&);
void as_multiplay_getSelectedServerFilterGameMode(const gameswf::fn_call&);
void as_multiplay_getSelectedFilterGameModeId(const gameswf::fn_call&);
void as_multiplay_getMapPathFromName(const gameswf::fn_call&);
void as_multiplay_playDemo(const gameswf::fn_call&);
void as_multiplay_getMapName(const gameswf::fn_call&);
void as_multiplay_getMapNameFromId(const gameswf::fn_call&);
void as_multiplay_getMapDescriptionFromId(const gameswf::fn_call&);
void as_multiplay_getSponsorLogoUrl(const gameswf::fn_call&);
void as_multiplay_getToggleFilter(const gameswf::fn_call&);
void as_multiplay_setToggleFilter(const gameswf::fn_call&);
void as_multiplay_updateFilter(const gameswf::fn_call&);
void as_profile_hasAward(const gameswf::fn_call&);
void as_profile_selectAward(const gameswf::fn_call&);
void as_profile_selectLatestAward(const gameswf::fn_call&);
void as_profile_hasThisAward(const gameswf::fn_call&);
void as_profile_getAwardName(const gameswf::fn_call&);
void as_profile_getAwardDescription(const gameswf::fn_call&);
void as_profile_getAwardLevel(const gameswf::fn_call&);
void as_profile_getAwardLatestDate(const gameswf::fn_call&);
void as_profile_getAwardFirstDate(const gameswf::fn_call&);
void as_multiplay_getLeaderboardName(const gameswf::fn_call&);
void as_multiplay_getLeaderboardDescription(const gameswf::fn_call&);
void as_multiplay_getLeaderboardCategoryId(const gameswf::fn_call&);
void as_multiplay_getLeaderboardId(const gameswf::fn_call&);
void as_multiplay_setLeaderboardId(const gameswf::fn_call&);
void as_multiplay_goFirstLeaderboard(const gameswf::fn_call&);
void as_multiplay_goLastLeaderboard(const gameswf::fn_call&);
void as_multiplay_goNextLeaderboard(const gameswf::fn_call&);
void as_multiplay_goPreviousLeaderboard(const gameswf::fn_call&);
void as_multiplay_goLeaderboardPlayer(const gameswf::fn_call&);
void as_playerstats_getNumPlayersInLeaderboard(const gameswf::fn_call&);
void as_playerstats_getLeaderboardDate(const gameswf::fn_call&);
void as_multiplay_getSelectedFilterGameMode(const gameswf::fn_call&);
void as_multiplay_getSelectedLeaderboardCategoryId(const gameswf::fn_call&);
void as_profile_getCurrentRankString(const gameswf::fn_call&);
void as_profile_getNextRankString(const gameswf::fn_call&);
void as_playerstats_getCurrentUnlockDescription(const gameswf::fn_call&);
void as_logic_getTeamsConId(const gameswf::fn_call&);
void as_logic_cacheCredits(const gameswf::fn_call&);
void as_logic_getRandomCreditsTexture(const gameswf::fn_call&);
void as_playerstats_getRoadKills(const gameswf::fn_call&);
void as_playerstats_getKitAccuracy(const gameswf::fn_call&);
void as_playerstats_getOpponentName(const gameswf::fn_call&);
void as_playerstats_getVictimName(const gameswf::fn_call&);
void as_playerstats_getOpponentRankId(const gameswf::fn_call&);
void as_playerstats_getVictimRankId(const gameswf::fn_call&);
void as_serverinfo_getMapName(const gameswf::fn_call&);
void as_serverinfo_getGameModeTitle(const gameswf::fn_call&);
void as_serverinfo_getGameModeDescription(const gameswf::fn_call&);
void as_serverinfo_getBackgroundTitle(const gameswf::fn_call&);
void as_serverinfo_getBackgroundDescription(const gameswf::fn_call&);
void as_singleplay_chooseMission(const gameswf::fn_call&);
void as_controlsettings_mapInput(const gameswf::fn_call&);
}
}}
using namespace dice::hfe;
using namespace dice::hfe::ui;
using namespace flash_menus_check;

static std::vector<std::string> g_log;
static std::string g_out;
static unsigned long long g_seed = 12345;

static std::string ni(long long v) { return "whole:" + std::to_string(v); }
static std::string nb(bool v) { return v ? "flag:true" : "flag:false"; }
static std::string ns(const std::string& v) { return "text:" + v; }
static std::string nl(const std::string& body) { return "[" + body + "]"; }
static void ask(const std::string& name, const std::string& args = "") {
    g_out += "ASK " + name + (args.empty() ? "" : " " + args) + "\n";
}
static void askn(const std::string& name, const std::vector<std::string>& args) {
    std::string a;
    for (size_t i = 0; i < args.size(); ++i) { if (i) a += " "; a += args[i]; }
    ask(name, a);
}

struct MockRender : StubISwiffRender {
    char preloadCredits() override { ask("ISwiffRender.preloadCredits"); return 0; }
    std::string getRandomCreditsName() override { ask("ISwiffRender.getRandomCreditsName"); return "credits.tga"; }
};

struct MockTeam : StubIMenuTeamManager {
    MenuTeam team;
    MockTeam() {
        team.teamId = 5; team.index = 0; team.name = "US"; team.path = "us.tga";
        MenuKit kit; kit.index = 0; kit.file = "kit.con"; kit.templateName = "KitTemplate";
        kit.hudName = "KitHud"; kit.sprintStaminaDissipationFactor = 0.25f;
        MenuEquipment eq; eq.tweakFile = "tweak"; eq.templateName = "gun";
        eq.displayName = "Display"; eq.description = "desc.gun";
        kit.equipment.push_back(eq);
        team.kits.push_back(kit);
    }
    int getTeamCount() override { ask("IMenuTeamManager.getTeamCount"); return 1; }
    MenuTeam* getTeam(unsigned int index) override { ask("IMenuTeamManager.getTeam", ni(index)); return &team; }
    MenuTeam* findTeamById(int id) override { ask("IMenuTeamManager.findTeamById", ni(id)); return &team; }
};

struct MockMod : StubIModInfo {
    Mod mod;
    std::vector<Mod> list;
    MockMod() {
        mod.path = "mods/bf2"; mod.name = "bf2"; mod.title = "Title"; mod.desc = "Desc";
        mod.url = "url"; mod.music = "music"; mod.logo = "logo"; mod.icon = "icon"; mod.version = "1.0";
        Map mp; mp.path = "maps/gulf"; mp.name = "Gulf"; mp.briefing = "Brief"; mp.briefingLocId = "";
        mod.maps.push_back(mp);
        mod.gameModes.push_back("gpm_cq");
        mod.importLevels = "import"; mod.spStartupMap = "sp";
        list.push_back(mod);
    }
    std::vector<Mod>* getModList() override { ask("IModInfo.getModList"); return &list; }
    const Mod* getCurrentMod() const override { ask("IModInfo.getCurrentMod"); return &mod; }
    std::string getNameFromGameMode(const std::string& gameMode) override {
        ask("IModInfo.getNameFromGameMode", ns(gameMode)); return "Conquest";
    }
};

struct MockDemo : StubIDemoLibrary {
    DemoLibraryEntry entry;
    MockDemo() {
        entry.version = 1; entry.serverName = "srv"; entry.path = "demos/a.demo";
        entry.name = "name"; entry.dateTime = "date"; entry.mapName = "map";
    }
    DemoLibraryEntry* getEntry(unsigned int index) override {
        ask("IDemoLibrary.getEntry", ni((long long)index)); return &entry;
    }
};

struct MockBrowser : StubIServerBrowser {
    ServerBrowserRecord record;
    MockBrowser() {
        record.entry.mapName = "Gulf"; record.entry.gameMode = "Conquest";
        record.entry.address = "1.2.3.4"; record.entry.queryPort = 15000;
        record.entry.hostPort = 16567; record.entry.hostName = "Host";
        record.details.sponsorText = "sponsor"; record.details.sponsorLogoUrl = "sponsor.png";
        record.details.communityLogoUrl = "community";
    }
    ServerBrowserRecord* getRecord(const std::string& address, int port, bool full, bool useCached) override {
        askn("IServerBrowser.getRecord", {ns(address), ni(port), nb(full), nb(useCached)});
        return &record;
    }
    bool fillLocalRecord(ServerBrowserRecord* out) override {
        ask("IServerBrowser.fillLocalRecord"); if (out) *out = record; return true;
    }
    void reset() override { ask("IServerBrowser.reset"); }
    bool queryAddress(const std::string& address, int port, bool viaMaster) override {
        askn("IServerBrowser.queryAddress", {ns(address), ni(port), nb(viaMaster)}); return true;
    }
    void setFilter(const std::string& filter) override { ask("IServerBrowser.setFilter", ns(filter)); }
};

struct MockControls : StubIControlSettings {
    void activateMouse() override { ask("IControlSettings.activateMouse"); }
    void deactivateMouse() override { ask("IControlSettings.deactivateMouse"); }
    std::string getActiveControlMapName() override { ask("IControlSettings.getActiveControlMapName"); return "active.map"; }
    bool selectControlMap(const std::string& name) override { ask("IControlSettings.selectControlMap", ns(name)); return true; }
    int mapNextInput(int input, bool alternate, int unused, bool second, bool gameInput) override {
        askn("IControlSettings.mapNextInput", {ni(input), nb(alternate), ni(unused), nb(second), nb(gameInput)});
        if (input == 5) return 1; if (input == 6) return 2; return 0;
    }
    std::string getMappedInputName() override { ask("IControlSettings.getMappedInputName"); return "Fire"; }
};

struct MockAwards : StubIPlayerAwards {
    AwardList sortListDate(const AwardList& list, bool newest) override {
        std::string body;
        for (const Award& a : list.awards) {
            body += ni(a.type) + "," + ni(a.id) + "," + ni(a.level) + "," + ni(a.when) + "," + ni(a.first) + "," +
                    ns(a.name) + "," + ns(a.description) + ",";
        }
        ask("IPlayerAwards.sortListDate", nl(body) + " " + nb(newest));
        return list;
    }
};

struct MockGeneral : GeneralSettingsStandIn {
    // GeneralSettings is final and its toggle methods are inline, so the C++ call reads this field
    // directly at the concrete offset (296 on this x64 build) rather than through the interface.
    char pad[288];
    int toggle;
    std::string favAddress = "1.2.3.4"; int favQuery = 15000; std::string favName = "Fav";
    MockGeneral() : toggle(-1) {}
    int getNumFavouriteServers() const override { ask("IGeneralSettings.getNumFavouriteServers"); return 0; }
    Entry* getFavouriteServer(unsigned int i) override {
        ask("IGeneralSettings.getFavouriteServer", ni(i));
        static Entry e; e.address = favAddress; e.queryPort = favQuery; e.name = favName; e.lastPlayed = 0;
        return &e;
    }
    void addFavouriteServer(const std::string& address, int queryPort, const std::string& hostName) override {
        askn("IGeneralSettings.addFavouriteServer", {ns(address), ni(queryPort), ns(hostName)});
    }
    Entry* findFavouriteServer(const std::string& address, int queryPort) override {
        askn("IGeneralSettings.findFavouriteServer", {ns(address), ni(queryPort)}); return nullptr;
    }
    bool removeFavouriteServerEntry(unsigned int i) override { ask("IGeneralSettings.removeFavouriteServerEntry", ni(i)); return true; }
    int getServerHistoryCount() const override { ask("IGeneralSettings.getServerHistoryCount"); return 0; }
    Entry* getServerHistory(unsigned int i) override {
        ask("IGeneralSettings.getServerHistory", ni(i));
        static Entry e; e.address = "5.6.7.8"; e.queryPort = 16000; e.name = "Hist"; e.lastPlayed = 0;
        return &e;
    }
    bool getToggleFilter(int mask) const override { ask("IGeneralSettings.getToggleFilter", ni(mask)); return true; }
    void setToggleFilter(int mask, bool on) override { askn("IGeneralSettings.setToggleFilter", {ni(mask), nb(on)}); }
};

struct MockHost : SwiffHostStandIn {
    MockRender render; MockTeam team; MockMod mod; MockDemo demo; MockBrowser browser;
    MockControls controls; MockAwards awards; MockGeneral general;
    std::string joinAddress = "1.2.3.4"; int joinPort = 15000;

    void* getCursor(int a) override { ask("ISwiffHost.getCursor", ni(a)); return (void*)1; }
    bool setBusy(int a) override { ask("ISwiffHost.setBusy", ni(a)); return true; }
    void clearBusy() override { ask("ISwiffHost.clearBusy"); }
    bool isDottedQuad(const std::string& a) override { ask("ISwiffHost.isDottedQuad", ns(a)); return true; }
    bool postMessage(const SwiffHostMessage& m) override {
        ask("ISwiffHost.postMessage", nl(ni(m.type) + "," + ni(m.code) + "," + ns(m.text) + ",")); return true;
    }
    std::string getServerListKind() override { ask("ISwiffHost.getServerListKind"); return "internet"; }
    IServerBrowser* getServerList(const std::string& k) override { ask("ISwiffHost.getServerList", ns(k)); return &browser; }
    IBase* getModInfo() override { ask("ISwiffHost.getModInfo"); return &mod; }
    IBase* getDemoLibrary() override { ask("ISwiffHost.getDemoLibrary"); return &demo; }
    IBase* getMenuTeamManager() override { ask("ISwiffHost.getMenuTeamManager"); return &team; }
    IBase* getPlayerAwards() override { ask("ISwiffHost.getPlayerAwards"); return &awards; }
    bool getServerEntries(std::vector<SwiffServerEntry>& out) override {
        ask("ISwiffHost.getServerEntries");
        SwiffServerEntry e; e.map = "Gulf"; e.gameMode = "Conquest"; e.size = 64; out.push_back(e); return true;
    }
    bool getSinglePlayerLevels(std::vector<SwiffSinglePlayerLevel>& out) override {
        ask("ISwiffHost.getSinglePlayerLevels");
        SwiffSinglePlayerLevel a; a.index = 7; a.name = "Level"; a.map = "Gulf"; a.mode = "Conquest"; out.push_back(a);
        SwiffSinglePlayerLevel b; b.index = 9; b.name = "Other"; b.map = "Oman"; b.mode = "Conquest"; out.push_back(b);
        return true;
    }
    bool requestHostServer(const SwiffSinglePlayerLevel* row) override {
        std::string body;
        if (row) body = ni(row->index) + "," + ns(row->name) + "," + ns(row->map) + "," + ns(row->mode) + ",";
        ask("ISwiffHost.requestHostServer", nl(body)); return true;
    }
    int pushEvent(MenuEvent& ev) override {
        std::string args;
        for (const std::string& a : ev.args) args += nl(ns(a) + ",");
        ask("ISwiffHost.pushEvent", nl(ni(ev.type) + "," + args + ",")); return 0;
    }
    void getSelectedServer(std::string& a, int* q, int* h) override {
        ask("ISwiffHost.getSelectedServer"); a = "1.2.3.4"; if (q) *q = 15000; if (h) *h = 16567;
    }
    const std::string& getJoinAddress() override { ask("ISwiffHost.getJoinAddress"); return joinAddress; }
    int getIntE58() override { ask("ISwiffHost.getIntE58"); return joinPort; }
    bool isGameLogicServer() override { ask("ISwiffHost.isGameLogicServer"); return false; }
    int getSelectedPlayerId() override { ask("ISwiffHost.getSelectedPlayerId"); return 12; }
    bool getCachedAwards(int id, IPlayerAwards::AwardList* out) override {
        ask("ISwiffHost.getCachedAwards", ni(id));
        if (out) { out->timestamp = 0; out->profileId = 0; out->awards.clear(); }
        return true;
    }
    bool getPlayerStatsRecord(int id, SwiffPlayerStatsRecord& r) override {
        ask("ISwiffHost.getPlayerStatsRecord", ni(id));
        r.playerId = id; r.nick = "Nick"; r.rank = 3;
        r.mvns = "Victim"; r.mvrs = 8; r.vmns = "Opponent"; r.vmrs = 7; r.osaa = 55; r.vrk = 4;
        return true;
    }
    std::string getRankName(int rank) override { ask("ISwiffHost.getRankName", ni(rank)); return "rank." + std::to_string(rank); }
    int getRankC(int rank) override { ask("ISwiffHost.getRankC", ni(rank)); return rank + 1; }
    bool getLocalizedString(std::wstring& out, const std::string& key) override {
        ask("ISwiffHost.getLocalizedString", ns(key)); out = L"Localized"; return true;
    }
    int getLeaderboardCategory() override { ask("ISwiffHost.getLeaderboardCategory"); return 0; }
    int getLeaderboardId() override { ask("ISwiffHost.getLeaderboardId"); return 0; }
    int getLeaderboardPosition() override { ask("ISwiffHost.getLeaderboardPosition"); return 21; }
    void setLeaderboardId(int id) override { ask("ISwiffHost.setLeaderboardId", ni(id)); }
    void setLeaderboardPosition(int pos) override { ask("ISwiffHost.setLeaderboardPosition", ni(pos)); }
    void goLeaderboardPlayer(int id) override { ask("ISwiffHost.goLeaderboardPlayer", ni(id)); }
    bool getLeaderboard(SwiffLeaderboardCache* cache, int request, int position) override {
        askn("ISwiffHost.getLeaderboard", {ni(request), ni(position)});
        if (!cache) return false;
        auto fill = [&](auto& g, int idx) { g.numPlayers = 100 + idx; g.updated = "2020-01-" + std::to_string(idx); g.rows.clear(); };
        fill(cache->overall, 0); fill(cache->risingStar, 1); fill(cache->commander, 2);
        fill(cache->combat, 3); fill(cache->teamwork, 4);
        for (int i = 0; i < 7; ++i) { fill(cache->kits[i], 5 + i); fill(cache->vehicles[i], 24 + i); }
        for (int i = 0; i < 12; ++i) fill(cache->weapons[i], 12 + i);
        cache->position = position;
        return true;
    }
    std::string formatDate(const time_t* when) override {
        if (!when) return "Day0";
        return "Day" + std::to_string((long long)*when);
    }
};

struct MockPlayer : SwiffPlayer {
    MockHost* host = nullptr; MockRender render;
    ISwiffHost* getSwiffHost() override { return host; }
    ISwiffRender* getRender() override { ask("ISwiffPlayer.getRender"); return &render; }
};

static void* cmSingleton(void*, const std::string& name) {
    extern MockHost* g_host;
    if (name == "SwiffHost") return static_cast<ISwiffHost*>(g_host);
    if (name == "GeneralSettings") return static_cast<IGeneralSettings*>(&g_host->general);
    if (name == "MenuTeamManager") return static_cast<IMenuTeamManager*>(&g_host->team);
    if (name == "ModInfo") return static_cast<IModInfo*>(&g_host->mod);
    if (name == "DemoLibrary") return static_cast<IDemoLibrary*>(&g_host->demo);
    if (name == "PlayerAwards") return static_cast<IPlayerAwards*>(&g_host->awards);
    if (name == "ControlSettings") return static_cast<IControlSettings*>(&g_host->controls);
    return nullptr;
}
static void cmAbort() { std::abort(); }
static void* g_cm_vtable[100];
MockHost* g_host = nullptr;

static std::string number_text(double n) {
    if (!std::isfinite(n)) return "nan";
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.15g", n);
    std::string s(buf);
    if (s.find('.') == std::string::npos && s.find('e') == std::string::npos && s.find("inf") == std::string::npos && s.find("nan") == std::string::npos)
        s += ".0";
    return s;
}
static std::string fmt_result(const gameswf::as_value& v) {
    switch (v.get_type()) {
        case gameswf::as_value::UNDEFINED: return "undefined";
        case gameswf::as_value::NULLTYPE: return "null";
        case gameswf::as_value::BOOLEAN: return v.to_bool() ? "bool:true" : "bool:false";
        case gameswf::as_value::STRING: return "text:" + std::string(v.to_string());
        case gameswf::as_value::NUMBER: return "number:" + number_text(v.to_number());
        case gameswf::as_value::OBJECT: return "object";
        default: return "other";
    }
}

static unsigned long long rnd(unsigned long long max) {
    g_seed = (g_seed * 1103515245ULL + 12345ULL) % 2147483648ULL;
    return (g_seed >> 8) % max;
}
static long long rand_i(long long lo, long long hi) { return lo + (long long)rnd((unsigned long long)(hi - lo + 1)); }
static bool rand_b() { return rnd(2) != 0; }
static const char* kStrings[] = {"1.2.3.4", "5.6.7.8", "MyServer", "Gulf", "Other", "maps/gulf",
    "gpm_cq", "1.2.3.4 15000", "5.6.7.8 16000", "1.2.3.4 15000 16567", "7_2", "7_0", "", "%%", "clause64", "bad"};
static std::string rand_s() { return kStrings[rnd(sizeof(kStrings)/sizeof(kStrings[0]))]; }

struct Arg { enum Kind { INT, BOOL, TEXT, NUM } kind; long long i; bool b; std::string s; double d; };
static Arg A_int(long long v) { return Arg{Arg::INT, v, false, "", 0}; }
static Arg A_bool(bool v) { return Arg{Arg::BOOL, 0, v, "", 0}; }
static Arg A_text(const std::string& v) { return Arg{Arg::TEXT, 0, false, v, 0}; }

static void run_case(const std::string& name, void (*fn)(const gameswf::fn_call&), const std::vector<Arg>& args) {
    gameswf::as_value result; // undefined
    gameswf::as_environment env;
    for (auto it = args.rbegin(); it != args.rend(); ++it) {
        if (it->kind == Arg::INT) env.push((double)it->i);
        else if (it->kind == Arg::BOOL) env.push(it->b);
        else if (it->kind == Arg::TEXT) env.push(it->s.c_str());
    }
    gameswf::fn_call call(&result, nullptr, &env, (int)args.size(), (int)args.size() - 1);
    g_out += "CASE " + name + "\n";
    fn(call);
    g_out += "ANS " + fmt_result(result) + "\n";
}

// Argument shape per offered function, in the same order as the Blood check program.
enum Shape { S_NONE, S_I, S_II, S_TSI, S_S, S_IS, S_IB, S_TB, S_TBF, S_IBBB, S_SB, S_B };
static const struct { const char* name; void (*fn)(const gameswf::fn_call&); Shape shape; } kCases[] = {
    {"Profile.getSprint", as_profile_getSprint, S_II},
    {"Multiplay.addFavourite", as_multiplay_addFavourite, S_TSI},
    {"Multiplay.removeFavourite", as_multiplay_removeFavourite, S_S},
    {"Multiplay.addHistoryToFavourites", as_multiplay_addHistoryToFavourites, S_S},
    {"Multiplay.addFavouriteServer", as_multiplay_addFavouriteServer, S_S},
    {"Multiplay.getSelectedServerFilterGameMode", as_multiplay_getSelectedServerFilterGameMode, S_NONE},
    {"Multiplay.getSelectedFilterGameModeId", as_multiplay_getSelectedFilterGameModeId, S_NONE},
    {"Multiplay.getMapPathFromName", as_multiplay_getMapPathFromName, S_S},
    {"Multiplay.playDemo", as_multiplay_playDemo, S_I},
    {"Multiplay.getMapName", as_multiplay_getMapName, S_I},
    {"Multiplay.getMapNameFromId", as_multiplay_getMapNameFromId, S_S},
    {"Multiplay.getMapDescriptionFromId", as_multiplay_getMapDescriptionFromId, S_S},
    {"Multiplay.getSponsorLogoUrl", as_multiplay_getSponsorLogoUrl, S_NONE},
    {"Multiplay.getToggleFilter", as_multiplay_getToggleFilter, S_I},
    {"Multiplay.setToggleFilter", as_multiplay_setToggleFilter, S_TBF},
    {"Multiplay.updateFilter", as_multiplay_updateFilter, S_NONE},
    {"Profile.hasAward", as_profile_hasAward, S_NONE},
    {"Profile.selectAward", as_profile_selectAward, S_S},
    {"Profile.selectLatestAward", as_profile_selectLatestAward, S_NONE},
    {"Profile.hasThisAward", as_profile_hasThisAward, S_S},
    {"Profile.getAwardName", as_profile_getAwardName, S_NONE},
    {"Profile.getAwardDescription", as_profile_getAwardDescription, S_NONE},
    {"Profile.getAwardLevel", as_profile_getAwardLevel, S_NONE},
    {"Profile.getAwardLatestDate", as_profile_getAwardLatestDate, S_NONE},
    {"Profile.getAwardFirstDate", as_profile_getAwardFirstDate, S_NONE},
    {"Multiplay.getLeaderboardName", as_multiplay_getLeaderboardName, S_NONE},
    {"Multiplay.getLeaderboardDescription", as_multiplay_getLeaderboardDescription, S_NONE},
    {"Multiplay.getLeaderboardCategoryId", as_multiplay_getLeaderboardCategoryId, S_NONE},
    {"Multiplay.getLeaderboardId", as_multiplay_getLeaderboardId, S_NONE},
    {"Multiplay.setLeaderboardId", as_multiplay_setLeaderboardId, S_I},
    {"Multiplay.goFirstLeaderboard", as_multiplay_goFirstLeaderboard, S_NONE},
    {"Multiplay.goLastLeaderboard", as_multiplay_goLastLeaderboard, S_NONE},
    {"Multiplay.goNextLeaderboard", as_multiplay_goNextLeaderboard, S_NONE},
    {"Multiplay.goPreviousLeaderboard", as_multiplay_goPreviousLeaderboard, S_NONE},
    {"Multiplay.goLeaderboardPlayer", as_multiplay_goLeaderboardPlayer, S_I},
    {"PlayerStats.getNumPlayersInLeaderboard", as_playerstats_getNumPlayersInLeaderboard, S_NONE},
    {"PlayerStats.getLeaderboardDate", as_playerstats_getLeaderboardDate, S_NONE},
    {"Multiplay.getSelectedFilterGameMode", as_multiplay_getSelectedFilterGameMode, S_NONE},
    {"Multiplay.getSelectedLeaderboardCategoryId", as_multiplay_getSelectedLeaderboardCategoryId, S_NONE},
    {"Profile.getCurrentRankString", as_profile_getCurrentRankString, S_NONE},
    {"Profile.getNextRankString", as_profile_getNextRankString, S_NONE},
    {"PlayerStats.getCurrentUnlockDescription", as_playerstats_getCurrentUnlockDescription, S_NONE},
    {"Logic.getTeamsConId", as_logic_getTeamsConId, S_I},
    {"Logic.cacheCredits", as_logic_cacheCredits, S_NONE},
    {"Logic.getRandomCreditsTexture", as_logic_getRandomCreditsTexture, S_NONE},
    {"PlayerStats.getRoadKills", as_playerstats_getRoadKills, S_NONE},
    {"PlayerStats.getKitAccuracy", as_playerstats_getKitAccuracy, S_NONE},
    {"PlayerStats.getOpponentName", as_playerstats_getOpponentName, S_NONE},
    {"PlayerStats.getVictimName", as_playerstats_getVictimName, S_NONE},
    {"PlayerStats.getOpponentRankId", as_playerstats_getOpponentRankId, S_NONE},
    {"PlayerStats.getVictimRankId", as_playerstats_getVictimRankId, S_NONE},
    {"ServerInfo.getMapName", as_serverinfo_getMapName, S_NONE},
    {"ServerInfo.getGameModeTitle", as_serverinfo_getGameModeTitle, S_NONE},
    {"ServerInfo.getGameModeDescription", as_serverinfo_getGameModeDescription, S_NONE},
    {"ServerInfo.getBackgroundTitle", as_serverinfo_getBackgroundTitle, S_NONE},
    {"ServerInfo.getBackgroundDescription", as_serverinfo_getBackgroundDescription, S_NONE},
    {"Singleplay.chooseMission", as_singleplay_chooseMission, S_I},
    {"ControlSettings.mapInput", as_controlsettings_mapInput, S_IBBB},
};

int main() {
    MockHost host;
    g_host = &host;
    for (int i = 0; i < 100; ++i) g_cm_vtable[i] = (void*)&cmAbort;
    g_cm_vtable[19] = (void*)&cmSingleton;
    static void* cm_object[1] = {g_cm_vtable};
    classManager = reinterpret_cast<ClassManager*>(cm_object);
    MockPlayer player;
    player.host = &host;
    (void)player;
    const int kRounds = 100;
    for (const auto& c : kCases) {
        for (int round = 0; round < kRounds; ++round) {
            std::vector<Arg> args;
            switch (c.shape) {
                case S_NONE: break;
                case S_I: args.push_back(A_int(rand_i(-2, 20))); break;
                case S_II: args.push_back(A_int(rand_i(0, 3))); args.push_back(A_int(0)); break;
                case S_TSI: args.push_back(A_text(rand_s())); args.push_back(A_text(rand_s())); args.push_back(A_int(rand_i(0, 2))); break;
                case S_S: args.push_back(A_text(rand_s())); break;
                case S_IS: args.push_back(A_int(rand_i(0, 5))); args.push_back(A_text(rand_s())); break;
                case S_IB: args.push_back(A_int(rand_i(-2, 20))); args.push_back(A_bool(rand_b())); break;
                case S_TB: args.push_back(A_int(rand_i(0, 5))); args.push_back(A_bool(rand_b())); break;
                case S_TBF: args.push_back(A_int(rand_i(-1, 3))); args.push_back(A_bool(rand_b())); args.push_back(A_text(rand_s())); break;
                case S_IBBB: args.push_back(A_int(rand_i(-2, 8))); args.push_back(A_bool(rand_b())); args.push_back(A_bool(rand_b())); args.push_back(A_bool(rand_b())); break;
                case S_SB: args.push_back(A_text(rand_s())); args.push_back(A_bool(rand_b())); break;
                case S_B: args.push_back(A_bool(rand_b())); break;
            }
            run_case(c.name, c.fn, args);
        }
    }
    std::fwrite(g_out.data(), 1, g_out.size(), stdout);
    return 0;
}
