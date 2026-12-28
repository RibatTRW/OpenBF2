// Runs the scripted host walk against the C++ SwiffHost (client image) and prints each answer.
#include "Menu/SwiffHost.h"
#include "Core/SettingsRepostitory.h"
#include "Core/StringUtil.h"
#include "Game/Utility/BuildNrUtil.h"
#include "Game/GameLogic/TicketHistory.h"
#include <cstdio>
#include <cstdarg>
#include <fstream>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace dice { namespace hfe {
static std::map<std::string, std::string> g_strings;
static std::map<std::string, int> g_ints;
static std::map<std::string, bool> g_bools;
static const float g_zero_f = 0.0f;
static const Vec3 g_zero_v3;
static const Vec4 g_zero_v4;
static const unsigned g_zero_u = 0;

SettingsRepostitory::SettingsRepostitory() {}
void SettingsRepostitory::addRef() {}
int SettingsRepostitory::getRef() { return 0; }
int SettingsRepostitory::release() { return 0; }
void* SettingsRepostitory::queryInterface(unsigned int) const { return 0; }
const int& SettingsRepostitory::intGet(const std::string& k, const int& d) { auto it = g_ints.find(k); return it == g_ints.end() ? d : it->second; }
void SettingsRepostitory::intSet(const std::string& k, const int& v) { g_ints[k] = v; }
bool SettingsRepostitory::intExists(const std::string& k) { return g_ints.count(k) != 0; }
void SettingsRepostitory::intErase(const std::string& k) { g_ints.erase(k); }
const float& SettingsRepostitory::floatGet(const std::string&, const float& d) { return d; }
void SettingsRepostitory::floatSet(const std::string&, const float&) {}
bool SettingsRepostitory::floatExists(const std::string&) { return false; }
void SettingsRepostitory::floatErase(const std::string&) {}
const unsigned& SettingsRepostitory::U32Get(const std::string&, const unsigned& d) { return d; }
void SettingsRepostitory::U32Set(const std::string&, const unsigned&) {}
bool SettingsRepostitory::U32Exists(const std::string&) { return false; }
void SettingsRepostitory::U32Erase(const std::string&) {}
const std::string& SettingsRepostitory::stringGet(const std::string& k, const std::string& d) { auto it = g_strings.find(k); return it == g_strings.end() ? d : it->second; }
void SettingsRepostitory::stringSet(const std::string& k, const std::string& v) { g_strings[k] = v; }
bool SettingsRepostitory::stringExists(const std::string& k) { return g_strings.count(k) != 0; }
void SettingsRepostitory::stringErase(const std::string& k) { g_strings.erase(k); }
const bool& SettingsRepostitory::boolGet(const std::string& k, const bool& d) { auto it = g_bools.find(k); return it == g_bools.end() ? d : it->second; }
void SettingsRepostitory::boolSet(const std::string& k, const bool& v) { g_bools[k] = v; }
bool SettingsRepostitory::boolExists(const std::string& k) { return g_bools.count(k) != 0; }
void SettingsRepostitory::boolErase(const std::string& k) { g_bools.erase(k); }
const Vec3& SettingsRepostitory::Vec3Get(const std::string&, const Vec3& d) { return d; }
void SettingsRepostitory::Vec3Set(const std::string&, const Vec3&) {}
bool SettingsRepostitory::Vec3Exists(const std::string&) { return false; }
void SettingsRepostitory::Vec3Erase(const std::string&) {}
const Vec4& SettingsRepostitory::Vec4Get(const std::string&, const Vec4& d) { return d; }
void SettingsRepostitory::Vec4Set(const std::string&, const Vec4&) {}
bool SettingsRepostitory::Vec4Exists(const std::string&) { return false; }
void SettingsRepostitory::Vec4Erase(const std::string&) {}

std::string formatString(const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    return std::string(buf);
}
int compareIgnoreCase(const std::string& a, const std::string& b) {
    size_t n = a.size() < b.size() ? a.size() : b.size();
    for (size_t i = 0; i < n; ++i) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return x < y ? -1 : 1;
    }
    return a.size() == b.size() ? 0 : (a.size() < b.size() ? -1 : 1);
}
void setLowerCase(std::string& s) { for (size_t i = 0; i < s.size(); ++i) if (s[i] >= 'A' && s[i] <= 'Z') s[i] += 32; }
}}


namespace dice { namespace hfe {
class BF2Engine; class IGame; class IGameLogic; class LoadStat; class ServerInfo;
class ServerSettings; class MapList; class ClassManager; class IBfSound;
extern BF2Engine* bf2Engine; extern IGame* game; extern IGameLogic* gameLogic;
extern LoadStat* loadStat; extern ServerInfo* serverInfo; extern ServerSettings* serverSettings;
extern MapList* mapList; extern ClassManager* classManager; extern IBfSound* g_bfSound;
namespace io { class FileManager; extern FileManager* fileManager; extern IBase* mainConsole;
extern IBase* controlMapManager; extern IBase* lexicon; }
namespace world { extern IBase* scoreManager; }
extern IBase* squadManager;
}}

namespace bf2 = dice::hfe;
static bf2::SettingsRepostitory* g_settings_obj = 0;
bf2::SettingsRepostitory* bf2::settings = 0;
bf2::BF2Engine* bf2::bf2Engine = 0;
bf2::IGame* bf2::game = 0;
bf2::IGameLogic* bf2::gameLogic = 0;
bf2::LoadStat* bf2::loadStat = 0;
bf2::ServerInfo* bf2::serverInfo = 0;
bf2::ServerSettings* bf2::serverSettings = 0;
bf2::MapList* bf2::mapList = 0;
bf2::ClassManager* bf2::classManager = 0;
bf2::IBfSound* bf2::g_bfSound = 0;
namespace dice { namespace hfe { namespace io { FileManager* fileManager = 0; }}}
namespace dice { namespace hfe { namespace io { IBase* mainConsole = 0; IBase* controlMapManager = 0; IBase* lexicon = 0; }}}
extern "C" void qr2_register_keyA(int, const char*) {}
extern "C" int GSIAvailableCheckThink() { return 0; }
extern "C" void GSIStartAvailableCheckA(const char*) {}

namespace dice { namespace hfe {
namespace BuildNrUtil {
const char* getBuildNrString() { return "1.5.3153-802.0"; }
int getNetVersionNumber() { return 0x150C5100; }
}
std::string getModName() { return "bf2"; }
std::string getServerName() { return ""; }
std::string getOS() { return "linux"; }
bool isExpansionPack() { return false; }
}}

namespace {
struct V {
    enum K { N, B, I, F, T, L } k;
    bool b; long long i; float f; std::string s; std::vector<V> l;
    V(): k(N), b(false), i(0), f(0) {}
    static V nothing() { return V(); }
    static V flag(bool x) { V v; v.k=B; v.b=x; return v; }
    static V whole(long long x) { V v; v.k=I; v.i=x; return v; }
    static V num(float x) { V v; v.k=F; v.f=x; return v; }
    static V text(const std::string& x) { V v; v.k=T; v.s=x; return v; }
    static V list(const std::vector<V>& x) { V v; v.k=L; v.l=x; return v; }
};
static const char* HEX = "0123456789abcdef";
static std::string hexbytes(const std::string& s) {
    std::string o; for (unsigned char c : s) { o += HEX[c >> 4]; o += HEX[c & 15]; } return o;
}
static std::string canon(const V& v) {
    char buf[64];
    switch (v.k) {
    case V::N: return "N";
    case V::B: return v.b ? "B1" : "B0";
    case V::I: snprintf(buf, sizeof buf, "I%lld", v.i); return buf;
    case V::F: { unsigned u; memcpy(&u, &v.f, 4); snprintf(buf, sizeof buf, "F%08x", u); return buf; }
    case V::T: return "T" + hexbytes(v.s);
    case V::L: { std::string o = "L("; for (size_t n = 0; n < v.l.size(); ++n) { if (n) o += ","; o += canon(v.l[n]); } return o + ")"; }
    }
    return "N";
}
struct Parser {
    const std::string& s; size_t p;
    Parser(const std::string& t): s(t), p(0) {}
    void ws() { while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) ++p; }
    bool done() { ws(); return p >= s.size(); }
    std::string word() { ws(); size_t a = p; while (p < s.size() && s[p] != ' ' && s[p] != '\t' && s[p] != '\n' && s[p] != '\r') ++p; return s.substr(a, p - a); }
    V arg() {
        ws();
        if (s[p] == '(') ++p;
        char c = s[p++];
        if (c == 'N') return V::nothing();
        if (c == 'B') { bool x = s[p++] == '1'; return V::flag(x); }
        if (c == 'I') { size_t a = p; if (s[p] == '-') ++p; while (p < s.size() && s[p] >= '0' && s[p] <= '9') ++p; return V::whole(strtoll(s.substr(a, p - a).c_str(), 0, 10)); }
        if (c == 'F') { std::string h = s.substr(p, 8); p += 8; unsigned u = (unsigned)strtoul(h.c_str(), 0, 16); float f; memcpy(&f, &u, 4); return V::num(f); }
        if (c == 'T') { size_t a = p; while (p < s.size() && ((s[p] >= '0' && s[p] <= '9') || (s[p] >= 'a' && s[p] <= 'f'))) ++p; std::string h = s.substr(a, p - a); std::string b; for (size_t n = 0; n + 1 < h.size(); n += 2) { char x[3] = { h[n], h[n+1], 0 }; b += (char)strtol(x, 0, 16); } return V::text(b); }
        if (c == 'L') { size_t a = p; while (p < s.size() && s[p] >= '0' && s[p] <= '9') ++p; int n = atoi(s.substr(a, p - a).c_str()); if (s[p] == ':') ++p; if (s[p] == '(') ++p; std::vector<V> items; for (int j = 0; j < n; ++j) items.push_back(arg()); if (p < s.size() && s[p] == ')') ++p; return V::list(items); }
        return V::nothing();
    }
};
static const V NONE;
static const V& at(const std::vector<V>& a, size_t i) { return i < a.size() ? a[i] : NONE; }
static int I(const std::vector<V>& a, size_t i) { return (int)at(a, i).i; }
static bool B(const std::vector<V>& a, size_t i) { return at(a, i).b; }
static float F(const std::vector<V>& a, size_t i) { const V& v = at(a, i); return v.k == V::F ? v.f : (float)v.i; }
static std::string T(const std::vector<V>& a, size_t i) { return at(a, i).s; }
static bool is_list(const V& v) { return v.k == V::L; }
static bool is_text(const V& v) { return v.k == V::T; }
static std::vector<V> list_at(const std::vector<V>& a, size_t i) { return at(a, i).l; }

static V encode_player(const bf2::SwiffEndOfRoundPlayer& p) {
    std::vector<V> x;
    x.push_back(V::text(p.name)); x.push_back(V::whole(p.kills)); x.push_back(V::whole(p.deaths));
    x.push_back(V::whole(p.score)); x.push_back(V::whole(p.teamScore)); x.push_back(V::whole(p.rank));
    x.push_back(V::whole(p.cmdScore)); x.push_back(V::flag(p.isSquadMate));
    x.push_back(V::flag(p.isCommander)); x.push_back(V::flag(p.isLocalPlayer));
    return V::list(x);
}
static std::vector<V> encode_players(const std::vector<bf2::SwiffEndOfRoundPlayer>& ps) {
    std::vector<V> o; for (const auto& p : ps) o.push_back(encode_player(p)); return o;
}
static V encode_team(const bf2::SwiffEndOfRoundTeam& t) {
    std::vector<V> x;
    x.push_back(V::text(t.name)); x.push_back(V::list(encode_players(t.players)));
    x.push_back(V::whole(t.bestSquadScore)); x.push_back(V::text(t.bestSquadName));
    x.push_back(encode_player(t.squadLeader)); x.push_back(V::list(encode_players(t.squadMembers)));
    x.push_back(V::whole(t.roundsWon));
    return V::list(x);
}
static V encode_top(const bf2::SwiffEndOfRoundTopPlayer& t) {
    std::vector<V> kits; for (int k : t.kits) kits.push_back(V::whole(k));
    std::vector<V> x;
    x.push_back(V::text(t.name)); x.push_back(V::whole(t.kills)); x.push_back(V::whole(t.deaths));
    x.push_back(V::whole(t.skillScore)); x.push_back(V::whole(t.teamScore)); x.push_back(V::whole(t.rank));
    x.push_back(V::whole(t.cmdScore)); x.push_back(V::flag(t.isSquadMate)); x.push_back(V::flag(t.isCommander));
    x.push_back(V::flag(t.isLocalPlayer)); x.push_back(V::whole(t.favouriteKit));
    x.push_back(V::whole(t.favouriteVehicle)); x.push_back(V::list(kits)); x.push_back(V::num(t.accuracy));
    x.push_back(V::whole(t.bulletsFired)); x.push_back(V::whole(t.bulletsHit)); x.push_back(V::text(t.team));
    return V::list(x);
}
static V encode_high(const bf2::SwiffEndOfRoundHighScore& h) {
    std::vector<V> x; x.push_back(V::text(h.name)); x.push_back(V::whole(h.rank)); x.push_back(V::whole(h.score)); return V::list(x);
}
static V encode_award(const bf2::SwiffEndOfRoundAward& a) {
    std::vector<V> x; x.push_back(V::whole(a.score)); x.push_back(V::text(a.name)); x.push_back(V::whole(a.rank)); return V::list(x);
}
static V encode_eor(const bf2::SwiffEndOfRoundInfo& info) {
    std::vector<V> x;
    x.push_back(V::text(info.mapName)); x.push_back(V::text(info.gameMode));
    x.push_back(V::whole(info.maxPlayers)); x.push_back(V::whole(info.mapSize));
    std::vector<V> teams; teams.push_back(encode_team(info.teams[0])); teams.push_back(encode_team(info.teams[1]));
    x.push_back(V::list(teams));
    std::vector<V> tops; for (const auto& t : info.topPlayers) tops.push_back(encode_top(t)); x.push_back(V::list(tops));
    std::vector<V> kits; for (const auto& k : info.kitLeaders) kits.push_back(encode_high(k)); x.push_back(V::list(kits));
    std::vector<V> vehs; for (const auto& v : info.vehicleLeaders) vehs.push_back(encode_high(v)); x.push_back(V::list(vehs));
    std::vector<V> awards; for (const auto& a : info.awards) awards.push_back(encode_award(a)); x.push_back(V::list(awards));
    x.push_back(V::whole(info.winner)); x.push_back(V::whole(info.victoryType));
    return V::list(x);
}
static V encode_summary(const bf2::SwiffEndOfRoundSummary& s) {
    std::vector<V> teams;
    for (int t = 0; t < 2; ++t) {
        std::vector<V> rows;
        for (const auto& p : s.teams[t].players) {
            std::vector<V> r;
            r.push_back(V::text(p.name)); r.push_back(V::text(p.text1C)); r.push_back(V::whole(p.score));
            r.push_back(V::whole(p.teamScore)); r.push_back(V::whole(p.kills)); r.push_back(V::whole(p.deaths));
            r.push_back(V::whole(p.field48)); rows.push_back(V::list(r));
        }
        std::vector<V> tt; tt.push_back(V::text(s.teams[t].name)); tt.push_back(V::list(rows)); tt.push_back(V::whole(s.teams[t].roundsWon));
        teams.push_back(V::list(tt));
    }
    std::vector<V> tickets;
    for (const auto& tk : s.ticketHistory.tickets) {
        std::vector<V> pairs;
        for (int n = 0; n < 2; ++n) { std::vector<V> q; q.push_back(V::text(tk.pair[n].text)); q.push_back(V::whole(tk.pair[n].value)); pairs.push_back(V::list(q)); }
        std::vector<V> te; te.push_back(V::text(tk.string0)); te.push_back(V::text(tk.string4));
        te.push_back(V::whole(tk.dword8)); te.push_back(V::whole(tk.dwordC)); te.push_back(V::whole(tk.dword10));
        te.push_back(V::list(pairs)); tickets.push_back(V::list(te));
    }
    std::vector<V> th; th.push_back(V::list(tickets));
    std::vector<V> out; out.push_back(V::list(teams)); out.push_back(V::whole(s.winner)); out.push_back(V::list(th));
    return V::list(out);
}

static V dispatch(bf2::SwiffHost& h, const std::string& w, const std::vector<V>& a) {
    // host state and settings accessors
    if (w == "ISwiffHost.init") return V::flag(h.init());
    if (w == "ISwiffHost.loadCredits") return V::flag(h.loadCredits());
    if (w == "ISwiffHost.recreateControlMap") return V::flag(h.recreateControlMap(T(a, 0)));
    if (w == "ISwiffHost.deleteControlMap") return V::flag(h.deleteControlMap(T(a, 0)));
    if (w == "ISwiffHost.update") { h.update(); return V::nothing(); }
    if (w == "ISwiffHost.onMenuActivated") { h.onMenuActivated(); return V::nothing(); }
    if (w == "ISwiffHost.pollEvent") { bf2::MenuEvent e; bool ok = h.pollEvent(e); if (!ok) return V::list({V::flag(false), V::list({V::whole(0), V::list({})})}); std::vector<V> arg; for (auto& s : e.args) arg.push_back(V::text(s)); return V::list({V::flag(true), V::list({V::whole(e.type), V::list(arg)})}); }
    if (w == "ISwiffHost.pushEvent") { bf2::MenuEvent e; e.type = 0; if (is_list(at(a,0))) { auto f = list_at(a, 0); e.type = (int)at(f,0).i; if (is_list(at(f,1))) { for (auto& it : at(f,1).l) e.args.push_back(it.k == V::T ? it.s : ""); } } return V::whole(h.pushEvent(e)); }
    if (w == "ISwiffHost.setFlag28") { h.setFlag28(B(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getFlag28") return V::flag(h.getFlag28());
    if (w == "ISwiffHost.getPlayerName") { std::string out; bool ok = h.getPlayerName(out, T(a,0)); return V::list({V::flag(ok), V::text(out)}); }
    if (w == "ISwiffHost.setPlayerName") return V::flag(h.setPlayerName(T(a,0)));
    if (w == "ISwiffHost.setLoadingProgress") { h.setLoadingProgress(F(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getLoadingProgress") return V::num(h.getLoadingProgress());
    if (w == "ISwiffHost.getGameStatus") return V::whole(h.getGameStatus());
    if (w == "ISwiffHost.getTimeUntilRestartMap") return V::num(h.getTimeUntilRestartMap());
    if (w == "ISwiffHost.getLoadingRecordString") return V::text(h.getLoadingRecordString());
    if (w == "ISwiffHost.getSpStartupMap") { std::string out; bool ok = h.getSpStartupMap(out); return V::list({V::flag(ok), V::text(out)}); }
    if (w == "ISwiffHost.getLocalizedString") { std::wstring out; bool ok = h.getLocalizedString(out, T(a,0)); std::string s(out.begin(), out.end()); return V::list({V::flag(ok), V::text(s)}); }
    if (w == "ISwiffHost.requestEvent1") return V::flag(h.requestEvent1());
    if (w == "ISwiffHost.requestQuit") return V::flag(h.requestQuit());
    if (w == "ISwiffHost.requestShutdownGame") return V::flag(h.requestShutdownGame());
    if (w == "ISwiffHost.isGameRunning") { bool o = false; bool r = h.isGameRunning(&o); return V::list({V::flag(r), V::flag(o)}); }
    if (w == "ISwiffHost.getMessageId") return V::whole(h.getMessageId());
    if (w == "ISwiffHost.setMessageId") { h.setMessageId(I(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getFrameLabel") return V::text(h.getFrameLabel());
    if (w == "ISwiffHost.setFrameLabel") { h.setFrameLabel(T(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getFlag7B8") return V::flag(h.getFlag7B8());
    if (w == "ISwiffHost.setFlag7B8") { h.setFlag7B8(B(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getGameStarting") return V::flag(h.getGameStarting());
    if (w == "ISwiffHost.setGameStarting") { h.setGameStarting(B(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getJoinAddressSetting") return V::text(h.getJoinAddressSetting());
    if (w == "ISwiffHost.getPasswordSetting") return V::text(h.getPasswordSetting());
    if (w == "ISwiffHost.getPortSetting") return V::whole(h.getPortSetting());
    if (w == "ISwiffHost.requestHostServer") { if (!is_list(at(a,0))) return V::flag(false); bf2::SwiffSinglePlayerLevel lv; auto f = a[0].l; lv.map = f.size() > 2 ? f[2].s : ""; lv.mode = f.size() > 3 ? f[3].s : ""; return V::flag(h.requestHostServer(&lv)); }
    if (w == "ISwiffHost.getSinglePlayerLevels") { std::vector<bf2::SwiffSinglePlayerLevel> out; bool ok = h.getSinglePlayerLevels(out); std::vector<V> rows; for (auto& l : out) rows.push_back(V::list({V::whole(l.index), V::text(l.name), V::text(l.map), V::text(l.mode)})); return V::list({V::flag(ok), V::list(rows)}); }
    if (w == "ISwiffHost.getMapListCount") { int out = 0; bool ok = h.getMapListCount(&out); return V::list({V::flag(ok), V::whole(out)}); }
    if (w == "ISwiffHost.clearServerEntries") return V::flag(h.clearServerEntries());
    if (w == "ISwiffHost.setServerEntries") { std::vector<bf2::SwiffServerEntry> e; if (is_list(at(a,0))) for (auto& row : a[0].l) if (row.k == V::L) { bf2::SwiffServerEntry s; s.map = row.l.size()>0?row.l[0].s:""; s.gameMode = row.l.size()>1?row.l[1].s:""; s.size = row.l.size()>2?(int)row.l[2].i:0; e.push_back(s); } return V::flag(h.setServerEntries(e)); }
    if (w == "ISwiffHost.getServerEntries") { std::vector<bf2::SwiffServerEntry> out; bool ok = h.getServerEntries(out); std::vector<V> rows; for (auto& e : out) rows.push_back(V::list({V::text(e.map), V::text(e.gameMode), V::whole(e.size)})); return V::list({V::flag(ok), V::list(rows)}); }
    if (w == "ISwiffHost.addServerEntry") return V::flag(h.addServerEntry(T(a,0), T(a,1), I(a,2)));
    if (w == "ISwiffHost.removeServerEntry") return V::flag(h.removeServerEntry((unsigned)I(a,0)));
    if (w == "ISwiffHost.moveServerEntry") return V::flag(h.moveServerEntry((unsigned)I(a,0), B(a,1)));
    if (w == "ISwiffHost.setSelectedServer") { h.setSelectedServer(T(a,0), I(a,1), I(a,2)); return V::nothing(); }
    if (w == "ISwiffHost.getSelectedServer") { std::string ad; int q=0, ho=0; h.getSelectedServer(ad,&q,&ho); return V::list({V::nothing(), V::text(ad), V::whole(q), V::whole(ho)}); }
    if (w == "ISwiffHost.getIndexedInt") return V::whole(h.getIndexedInt(I(a,0)));
    if (w == "ISwiffHost.setIndexedInt") { h.setIndexedInt(I(a,0), I(a,1)); return V::nothing(); }
    if (w == "ISwiffHost.getServerSettingsInfo") { std::string ip; int q=0, p=0; bool ok = h.getServerSettingsInfo(ip,&q,&p); return V::list({V::flag(ok), V::text(ip), V::whole(q), V::whole(p)}); }
    if (w == "ISwiffHost.getModDirectorySetting") return V::text(h.getModDirectorySetting());
    if (w == "ISwiffHost.getModCount") { int out=0; bool ok = h.getModCount(&out); return V::list({V::flag(ok), V::whole(out)}); }
    if (w == "ISwiffHost.requestActivateMod") { std::string m = T(a,0); return V::flag(h.requestActivateMod(is_text(at(a,0)) ? &m : 0)); }
    if (w == "ISwiffHost.requestBrowseModHomepage") { bf2::IModInfo::Mod m; if (is_text(at(a,0))) m.url = T(a,0); else if (is_list(at(a,0)) && at(a,0).l.size() > 1) m.url = at(a,0).l[1].s; return V::flag(h.requestBrowseModHomepage(is_text(at(a,0)) || is_list(at(a,0)) ? &m : 0)); }
    if (w == "ISwiffHost.getVersionString") { std::string out; bool ok = h.getVersionString(out); return V::list({V::flag(ok), V::text(out)}); }
    if (w == "ISwiffHost.getVersionStringValue") return V::text(h.getVersionStringValue());
    if (w == "ISwiffHost.isGameLogicServer") return V::flag(h.isGameLogicServer());
    if (w == "ISwiffHost.setEndOfRoundInfo") return V::flag(h.setEndOfRoundInfo(T(a,0), F(a,1)));
    if (w == "ISwiffHost.resetEndOfRoundInfo") return V::whole(h.resetEndOfRoundInfo());
    if (w == "ISwiffHost.getServerListKind") return V::text(h.getServerListKind());
    if (w == "ISwiffHost.getLeaderboardCategory") return V::whole(h.getLeaderboardCategory());
    if (w == "ISwiffHost.getLeaderboardId") return V::whole(h.getLeaderboardId());
    if (w == "ISwiffHost.getLeaderboardPosition") return V::whole(h.getLeaderboardPosition());
    if (w == "ISwiffHost.getIntE98") return V::whole(h.getIntE98());
    if (w == "ISwiffHost.getGameMode") return V::text(h.getGameMode());
    if (w == "ISwiffHost.setServerListKind") { h.setServerListKind(T(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.setLeaderboardCategory") { h.setLeaderboardCategory(I(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.setLeaderboardId") { h.setLeaderboardId(I(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.setLeaderboardPosition") { h.setLeaderboardPosition(I(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.setIntE98") { h.setIntE98(I(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.setGameMode") { h.setGameMode(T(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getEndOfRoundInfo") return encode_eor(*h.getEndOfRoundInfo());
    if (w == "ISwiffHost.getTeamName") return V::text(h.getTeamName(I(a,0)));
    if (w == "ISwiffHost.getJoinPassword") return V::text(h.getJoinPassword());
    if (w == "ISwiffHost.setJoinPassword") { h.setJoinPassword(T(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.playSound") return V::flag(h.playSound(T(a,0)));
    if (w == "ISwiffHost.getEndOfRoundSummary") { bf2::SwiffEndOfRoundSummary out; bool ok = h.getEndOfRoundSummary(out); return V::list({V::flag(ok), encode_summary(out)}); }
    if (w == "ISwiffHost.getRankName") return V::text(h.getRankName(I(a,0)));
    if (w == "ISwiffHost.getRankB") return V::whole(h.getRankB(I(a,0)));
    if (w == "ISwiffHost.getRankC") return V::whole(h.getRankC(I(a,0)));
    if (w == "ISwiffHost.getRankCount") return V::whole(h.getRankCount());
    if (w == "ISwiffHost.setViewportSize") { h.setViewportSize(I(a,0), I(a,1)); return V::nothing(); }
    if (w == "ISwiffHost.getViewportSize") { unsigned wd=0, ht=0; h.getViewportSize(&wd,&ht); return V::list({V::nothing(), V::whole(wd), V::whole(ht)}); }
    if (w == "ISwiffHost.postMessage") {
        bf2::SwiffHostMessage m; int kind=0, code=0; std::string text;
        if (a.size() >= 3) { kind=I(a,0); text=T(a,1); code=I(a,2); }
        else if (is_list(at(a,0))) { auto f=a[0].l; kind=(int)at(f,0).i; code=(int)at(f,1).i; text=at(f,2).s; }
        m.type=kind; m.code=code; m.text=text; return V::flag(h.postMessage(m));
    }
    if (w == "ISwiffHost.getMessageCount") return V::whole(h.getMessageCount());
    if (w == "ISwiffHost.getMessageByType") { bf2::SwiffHostMessage* m = h.getMessageByType(I(a,0), I(a,1)); if (!m) return V::list({V::whole(0), V::whole(0), V::text("")}); return V::list({V::whole(m->type), V::whole(m->code), V::text(m->text)}); }
    if (w == "ISwiffHost.getMessage") { bf2::SwiffHostMessage* m = h.getMessage(I(a,0)); if (!m) return V::list({V::whole(0), V::whole(0), V::text("")}); return V::list({V::whole(m->type), V::whole(m->code), V::text(m->text)}); }
    if (w == "ISwiffHost.removeMessageByType") return V::flag(h.removeMessageByType(I(a,0), I(a,1)));
    if (w == "ISwiffHost.removeMessage") return V::flag(h.removeMessage((unsigned)I(a,0)));
    if (w == "ISwiffHost.clearMessages") { h.clearMessages(); return V::nothing(); }
    if (w == "ISwiffHost.countMessagesByType") return V::whole(h.countMessagesByType(I(a,0)));
    if (w == "ISwiffHost.popLastMessage") { bf2::SwiffHostMessage m; bool ok = h.popLastMessage(m, B(a,0)); return V::list({V::flag(ok), V::list({V::whole(m.type), V::whole(m.code), V::text(m.text)})}); }
    if (w == "ISwiffHost.removeLastMessage") return V::flag(h.removeLastMessage());
    if (w == "ISwiffHost.setMessagesEnabled") return V::flag(h.setMessagesEnabled(B(a,0)));
    if (w == "ISwiffHost.areMessagesEnabled") return V::flag(h.areMessagesEnabled());
    if (w == "ISwiffHost.getPendingRecord") { int code=0; std::string text; bool ok = h.getPendingRecord(&code, text); return V::list({V::flag(ok), V::whole(code), V::text(text)}); }
    if (w == "ISwiffHost.setPendingRecord") { h.setPendingRecord(I(a,0), T(a,1)); return V::nothing(); }
    if (w == "ISwiffHost.getSelectedPlayerId") return V::whole(h.getSelectedPlayerId());
    if (w == "ISwiffHost.setSelectedPlayerId") { h.setSelectedPlayerId(I(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getSelectedPlayerName") return V::text(h.getSelectedPlayerName());
    if (w == "ISwiffHost.formatDate") { time_t t = (time_t)I(a,0); return V::text(h.formatDate(&t)); }
    if (w == "ISwiffHost.formatDuration") return V::text(h.formatDuration(I(a,0)));
    if (w == "ISwiffHost.getStorageString") return V::text(h.getStorageString(T(a,0), T(a,1)));
    if (w == "ISwiffHost.setStorageString") { h.setStorageString(T(a,0), T(a,1)); return V::nothing(); }
    if (w == "ISwiffHost.removeStorageString") { h.removeStorageString(T(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.handleProfileTransition") { h.handleProfileTransition(T(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.isDottedQuad") return V::flag(h.isDottedQuad(T(a,0)));
    if (w == "ISwiffHost.setJoinAddress") { h.setJoinAddress(T(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getJoinAddress") return V::text(h.getJoinAddress());
    if (w == "ISwiffHost.setIntE58") { h.setIntE58(I(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getIntE58") return V::whole(h.getIntE58());
    if (w == "ISwiffHost.requestRestartMenu") { h.requestRestartMenu(); return V::nothing(); }
    if (w == "ISwiffHost.validateProfileName") { std::string err; bool ok = h.validateProfileName(T(a,0), err); return V::list({V::flag(ok), V::text(err)}); }
    if (w == "ISwiffHost.setFlagE80") { h.setFlagE80(B(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getFlagE80OrNotE81") return V::flag(h.getFlagE80OrNotE81());
    if (w == "ISwiffHost.setFlagE81") { h.setFlagE81(B(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getFlagE81") return V::flag(h.getFlagE81());
    if (w == "ISwiffHost.clearLastFetchId") { h.clearLastFetchId(); return V::nothing(); }
    if (w == "ISwiffHost.getIntE94") return V::whole(h.getIntE94());
    if (w == "ISwiffHost.setIntE94") { h.setIntE94(I(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.requestBrowseUrl") return V::flag(h.requestBrowseUrl(T(a,0)));
    if (w == "ISwiffHost.addRank") { h.addRank(I(a,0), I(a,1), I(a,2), I(a,3), T(a,4)); return V::nothing(); }
    if (w == "ISwiffHost.getFlagEA8") return V::flag(h.getFlagEA8());
    if (w == "ISwiffHost.setFlagEA8") { h.setFlagEA8(B(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.setBusy") return V::flag(h.setBusy(I(a,0)));
    if (w == "ISwiffHost.clearBusy") { h.clearBusy(); return V::nothing(); }
    if (w == "ISwiffHost.getBusy") return V::whole(h.getBusy());
    if (w == "ISwiffHost.getPage") return V::whole(h.getPage());
    if (w == "ISwiffHost.setPage") { h.setPage(I(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getFlagEC4") return V::flag(h.getFlagEC4());
    if (w == "ISwiffHost.setFlagEC4") { h.setFlagEC4(B(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.checkDisc") return V::flag(h.checkDisc());
    if (w == "ISwiffHost.reportNoDisc") { h.reportNoDisc(); return V::nothing(); }
    if (w == "ISwiffHost.addEntryEC8") { h.addEntryEC8(T(a,0), I(a,1)); return V::nothing(); }
    if (w == "ISwiffHost.setStringED8") { h.setStringED8(T(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getFlagF04") return V::flag(h.getFlagF04());
    if (w == "ISwiffHost.setFlagF04") { h.setFlagF04(B(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.setStringE5C") { h.setStringE5C(T(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getStringE5C") return V::text(h.getStringE5C());
    if (w == "ISwiffHost.getConnectToIpPort") return V::whole(h.getConnectToIpPort());
    if (w == "ISwiffHost.setConnectToIpPort") { h.setConnectToIpPort(I(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getConnectToIpHost") return V::text(h.getConnectToIpHost());
    if (w == "ISwiffHost.setConnectToIpHost") { h.setConnectToIpHost(T(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getIntF08") return V::whole(h.getIntF08());
    if (w == "ISwiffHost.setIntF08") { h.setIntF08(I(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.isRunningWithUnsupportedDrivers") return V::flag(h.isRunningWithUnsupportedDrivers());
    if (w == "ISwiffHost.getFloatF0C") return V::num(h.getFloatF0C());
    if (w == "ISwiffHost.setFloatF0C") { h.setFloatF0C(F(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.setFlagF10") { h.setFlagF10(B(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getFlagF10") return V::flag(h.getFlagF10());
    if (w == "ISwiffHost.getIntF14") return V::whole(h.getIntF14());
    if (w == "ISwiffHost.setIntF14") { h.setIntF14(I(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.setFlagF18") { h.setFlagF18(B(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getFlagF18") return V::flag(h.getFlagF18());
    if (w == "ISwiffHost.getServerNameString") return V::text(*h.getServerNameString());
    if (w == "ISwiffHost.getRect") { int out[4]={0,0,0,0}; h.getRect(out); return V::list({V::nothing(), V::list({V::whole(out[0]), V::whole(out[1]), V::whole(out[2]), V::whole(out[3])})}); }
    if (w == "ISwiffHost.setRect") { h.setRect(I(a,0), I(a,1), I(a,2), I(a,3)); return V::nothing(); }
    if (w == "ISwiffHost.setServerMod") { h.setServerMod(T(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getServerMod") return V::text(h.getServerMod());
    if (w == "ISwiffHost.getIntF4C") return V::whole(h.getIntF4C());
    if (w == "ISwiffHost.setIntF4C") { h.setIntF4C(I(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.isPlayingDemo") return V::flag(h.isPlayingDemo());
    if (w == "ISwiffHost.getModName") return V::text(h.getModName());
    if (w == "ISwiffHost.slot368") return V::flag(h.slot368(T(a,0), T(a,1), I(a,2)));
    if (w == "ISwiffHost.getExpansionPack") return V::whole(h.getExpansionPack(T(a,0)));
    if (w == "ISwiffHost.getLanguageSetting") return V::text(h.getLanguageSetting());
    if (w == "ISwiffHost.parseResolution") { int ww=0, hh=0, hz=0; h.parseResolution(T(a,0), &ww, &hh, &hz); return V::list({V::nothing(), V::whole(ww), V::whole(hh), V::whole(hz)}); }
    if (w == "ISwiffHost.getFlagF2C") return V::flag(h.getFlagF2C());
    if (w == "ISwiffHost.setFlagF2C") { h.setFlagF2C(B(a,0)); return V::nothing(); }
    if (w == "ISwiffHost.getServerInfoNoVehicles") return V::flag(h.getServerInfoNoVehicles());
    if (w == "ISwiffHost.getServerInfoAlwaysTrue") return V::flag(h.getServerInfoAlwaysTrue());
    if (w == "ISwiffHost.getServerInfoRoundsPerMap") return V::whole(h.getServerInfoRoundsPerMap());
    if (w == "ISwiffHost.getServerInfoSpawnTime") return V::whole(h.getServerInfoSpawnTime());
    if (w == "ISwiffHost.getServerInfoTimeLimit") return V::whole(h.getServerInfoTimeLimit());
    if (w == "ISwiffHost.getServerInfoTicketRatio") return V::whole(h.getServerInfoTicketRatio());
    if (w == "ISwiffHost.getServerInfoTeamRatioPercent") return V::whole(h.getServerInfoTeamRatioPercent());
    if (w == "ISwiffHost.getServerInfoAutoBalanceTeam") return V::flag(h.getServerInfoAutoBalanceTeam());
    if (w == "ISwiffHost.getServerInfoUseGlobalUnlocks") return V::flag(h.getServerInfoUseGlobalUnlocks());
    if (w == "ISwiffHost.getServerInfoCoopBotRatio") return V::num(h.getServerInfoCoopBotRatio());
    if (w == "ISwiffHost.getServerInfoCoopBotCount") return V::whole(h.getServerInfoCoopBotCount());
    if (w == "ISwiffHost.getServerInfoCoopBotDifficulty") return V::num(h.getServerInfoCoopBotDifficulty());
    if (w == "ISwiffHost.checkGameConnected") return V::flag(h.checkGameConnected());
    if (w == "ISwiffHost.getCurrentMapName") return V::text(h.getCurrentMapName());
    if (w == "ISwiffHost.getCurrentMapGameMode") return V::text(h.getCurrentMapGameMode());
    if (w == "ISwiffHost.getCurrentMapMaxPlayers") return V::whole(h.getCurrentMapMaxPlayers());
    if (w == "ISwiffHost.getCurrentMapSize") return V::whole(h.getCurrentMapSize());
    if (w == "ISwiffHost.isLocalPlayerName") return V::flag(h.isLocalPlayerName(T(a,0)));
    fprintf(stderr, "unknown method %s\n", w.c_str());
    return V::text("UNBUILT");
}
}

int main(int argc, char** argv) {
    if (argc != 2) { fprintf(stderr, "usage: oracle SCRIPT\n"); return 2; }
    static unsigned char server_info_storage[0x100] = {0};
    bf2::serverInfo = reinterpret_cast<bf2::ServerInfo*>(server_info_storage);
    bf2::settings = new bf2::SettingsRepostitory();
    bf2::SwiffHost* hp = new bf2::SwiffHost();
    bf2::SwiffHost& h = *hp;
    std::ifstream in(argv[1]);
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
        Parser ps(line);
        if (ps.done()) continue;
        std::string w = ps.word();
        std::vector<V> a;
        while (!ps.done()) a.push_back(ps.arg());
        std::string args;
        for (size_t k = 0; k < a.size(); ++k) { if (k) args += " "; args += canon(a[k]); }
        V r = dispatch(h, w, a);
        printf("%d:%s(%s)=%s\n", n, w.c_str(), args.c_str(), canon(r).c_str());
        ++n;
    }
    return 0;
}
