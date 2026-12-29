// Plays a script of calls on the game's own BF2HudManager (the functions D6 follows) and prints
// every field after every call. checks/programs/check_D6 plays the same script in Blood.
//
// Usage: D6 <script>
//
// Stub owners (HudInformationAdapter, HudRadio) record the calls the manager makes on them.
#include <cstdint>
#include <cstdio>
#include <list>
#include <new>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "Core/EventManager.h"
#include "Core/Ids.h"
#include "Core/System.h"
#include "IO/Input/GameInput.h"
#include "IO/Input/PlayerInput.h"
#include "Menu/BF2HudManager.h"
#include "Menu/HudInformationAdapter.h"
#include "Menu/HudRadio.h"
#include "Menu/MenuViewport.h"
#include "Game/Objects/Game/CommanderToolsManager.h"
using namespace dice::hfe;
using namespace dice::hfe::hud;

namespace dice { namespace hfe {
namespace world { CommanderToolsManager* commanderToolsManager = nullptr; }
EventManager* eventManager = 0;
EventManager* frameEventManager = 0;
namespace hud { BF2HudManager* hudManager = 0; }
} }

namespace {
struct AdapterLog
{
    std::map<std::string, bool> bools;
    std::map<std::string, int> ints;
    std::map<std::string, std::string> strings;
    int hudMode = 0;
    int modeCalls = 0;
};
std::map<HudInformationAdapter*, AdapterLog> adapterLogs;
AdapterLog& alog(HudInformationAdapter* a) { return adapterLogs[a]; }
std::map<HudRadio*, int> radioResets;
}

// The adapter is a stand-in owner: it records what the manager asks of it.
HudInformationAdapter::HudInformationAdapter() : m_system(0), m_mapZoom(1), m_field010(0), m_field014(0), m_field018(0) {}
HudInformationAdapter::~HudInformationAdapter() {}
void HudInformationAdapter::setSystem(meme::System* s) { m_system = s; }
bool HudInformationAdapter::registerData() { return true; }
bool HudInformationAdapter::registerFunctions() { return true; }
bool HudInformationAdapter::setBool(std::string name, bool value) { alog(this).bools[name] = value; return true; }
bool HudInformationAdapter::getBool(std::string name) { auto& b = alog(this).bools; auto it = b.find(name); return it != b.end() && it->second; }
bool HudInformationAdapter::setInt(std::string name, int value) { alog(this).ints[name] = value; return true; }
int HudInformationAdapter::getInt(std::string name) { auto& i = alog(this).ints; auto it = i.find(name); return it == i.end() ? 0 : it->second; }
bool HudInformationAdapter::setString(std::string name, std::string value) { alog(this).strings[name] = value; return true; }
bool HudInformationAdapter::setWideString(std::string name, std::wstring value) { alog(this).strings[name] = std::string(value.begin(), value.end()); return true; }
float HudInformationAdapter::getFloat(std::string) { return 0.0f; }
bool HudInformationAdapter::setFloat(std::string, float) { return true; }
void HudInformationAdapter::handleEvent(EventCategory, unsigned int, EventNode*, void*) {}
void HudInformationAdapter::setMapZoom(int z) { m_mapZoom = z; }
int HudInformationAdapter::getMapZoom() { return m_mapZoom; }
void HudInformationAdapter::setMapStatic(bool v) { setBool("MapStatic", v); }
void HudInformationAdapter::setCloseToMine(bool v) { setBool("CloseToMine", v); }
void HudInformationAdapter::setDisplayTickets(bool v) { setBool("EnemyTicketsShow", v); }
void HudInformationAdapter::setTeam(int team) { alog(this).ints["Team"] = team; }
void HudInformationAdapter::setSelectedTeam(int team) { alog(this).ints["SelectedTeam"] = team; }
bool HudInformationAdapter::setSelectedKit(int) { return true; }
bool HudInformationAdapter::setKitIconCount(int) { return true; }
void HudInformationAdapter::updateVictory() {}
void HudInformationAdapter::setField014(int v) { m_field014 = v; }
void HudInformationAdapter::setHudMode(int mode)
{
    AdapterLog& log = alog(this);
    log.hudMode = mode;
    log.modeCalls += 1;
}

// The radio is a stand-in owner too; its state lives in the shipped fields.
HudRadio::HudRadio() : m_active(false), m_enabled(true), m_path("1"), m_prefix(""), m_count(1) {}
HudRadio::~HudRadio() {}
void HudRadio::configure(std::string prefix, int count) { m_prefix = prefix; m_count = count; }
void HudRadio::setPrefix(std::string prefix) { m_prefix = prefix; }
bool HudRadio::selectOption(const std::string&) { return true; }
void HudRadio::reset() { m_path = "1"; m_active = false; radioResets[this] += 1; }
void HudRadio::setEnabled(bool e) { m_enabled = e; }
bool HudRadio::isEnabled() { return m_enabled; }
void HudRadio::addEntry(std::string, std::string, std::string) {}
bool HudRadio::isActive() { return m_active; }
void HudRadio::setActive(bool a) { m_active = a; }
void HudRadio::updateString(const char**, const char*) {}
std::wstring HudRadio::getText(std::string) { return std::wstring(); }
std::string HudRadio::getCommand(std::string) { return std::string(); }

namespace {
struct Call { int cat; unsigned int id; std::string name; };
struct Recorder : EventManager
{
    std::vector<Call> calls;
    bool registerEvent(EventCategory c, unsigned int id, const std::string& name) override
    {
        calls.push_back(Call{int(c), id, name});
        return true;
    }
};
unsigned bitsf(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }
std::string join(const std::vector<Call>& calls)
{
    std::string out;
    for (size_t i = 0; i < calls.size(); ++i)
    {
        if (i) out += ";";
        char b[128];
        std::snprintf(b, sizeof b, "%d:%u:", calls[i].cat, calls[i].id);
        out += b; out += calls[i].name;
    }
    return out;
}
std::string joinStr(const std::vector<std::string>& v)
{
    std::string out;
    for (size_t i = 0; i < v.size(); ++i) { if (i) out += ","; out += v[i]; }
    return out;
}
std::string joinList(const std::list<std::string>& v)
{
    std::string out; bool first = true;
    for (const auto& s : v) { if (!first) out += ","; out += s; first = false; }
    return out;
}
std::string joinInts(const std::list<int>& v)
{
    std::string out; bool first = true;
    for (int x : v) { if (!first) out += ","; out += std::to_string(x); first = false; }
    return out;
}
struct Driver
{
    BF2HudManager* m = nullptr;
    HudInformationAdapter* adapter = nullptr;
    HudRadio radios[5];
    Recorder* rec = nullptr;
    std::wstring out;
    int defaultEdit[3] = {0x0B41, 0x0E01, 0x0B42}; // selectors 1,2,3
    int defaultData[3] = {0x0A81, 0x0DC1, 0x0A82};

    void fresh()
    {
        m = new BF2HudManager();
        m->m_field178 = 0; // constructor leaves this handle untouched; start it at the Blood default
        m->m_field089 = false; // constructor leaves this chat flag untouched; start it at the Blood default
        m->m_order.orderId = 0; m->m_order.targetNetId = 0; m->m_order.flag2C = false; // untouched by the constructor
        adapter = new HudInformationAdapter();
        for (int i = 0; i < 5; ++i) { new (&radios[i]) HudRadio(); radioResets[&radios[i]] = 0; }
        rec = new Recorder();
        eventManager = rec;
        hudManager = m;
        m->m_field0b4[0] = reinterpret_cast<dice::meme::BfEditData*>(std::uintptr_t(defaultEdit[0]));
        m->m_field0e0 = reinterpret_cast<dice::meme::BfEditData*>(std::uintptr_t(defaultEdit[1]));
        m->m_field0b4[1] = reinterpret_cast<dice::meme::BfEditData*>(std::uintptr_t(defaultEdit[2]));
        m->m_field0a8[0] = reinterpret_cast<dice::meme::Data*>(std::uintptr_t(defaultData[0]));
        m->m_field0dc = reinterpret_cast<dice::meme::Data*>(std::uintptr_t(defaultData[1]));
        m->m_field0a8[1] = reinterpret_cast<dice::meme::Data*>(std::uintptr_t(defaultData[2]));
    }
    unsigned tok(void* p) const { return unsigned(std::uintptr_t(p)); }
    unsigned ownerTok(void* p) const { return unsigned(std::uintptr_t(p)); }
    unsigned adapterTok() const { return m->m_field104 == adapter ? 1u : 0u; }
    unsigned radioTok(HudRadio* p)
    {
        if (!p) return 0u;
        for (int i = 0; i < 5; ++i) if (p == &radios[i]) return unsigned(i + 1);
        return 0u;
    }
    std::string digest()
    {
        std::ostringstream o;
        AdapterLog& al = alog(adapter);
        auto B = [&](const char* k, bool v) { o << k << "=" << (v ? 1 : 0) << " "; };
        auto I = [&](const char* k, long long v) { o << k << "=" << v << " "; };
        auto F = [&](const char* k, float v) { o << k << "=" << bitsf(v) << " "; };
        auto S = [&](const char* k, const std::string& v) { o << k << "=" << v.size() << ":" << v << " "; };
        I("mode", m->m_field250); I("prev", m->m_field254); I("maxcps", m->m_field150);
        F("ptw", m->m_field154); F("pth", m->m_field158); B("pton", m->m_field15c);
        I("csens", m->m_field17c); I("psens", m->m_field180);
        I("te0", (long long)m->m_field164); I("te1", (long long)m->m_field168);
        I("te2", (long long)m->m_field16c); I("te3", (long long)m->m_field170);
        I("te4", (long long)m->m_field174); I("te5", (long long)m->m_field178);
        I("f184", (long long)m->m_field184); I("f188", (long long)m->m_field188);
        F("cmx", m->m_field1f8); F("cmy", m->m_field1fc); F("cw", m->m_field200); F("ch", m->m_field204);
        F("cx", m->m_field208); F("cy", m->m_field20c);
        F("smx", m->m_field210); F("smy", m->m_field214); F("sw", m->m_field218); F("sh", m->m_field21c);
        F("sx", m->m_field220); F("sy", m->m_field224);
        I("sid", m->m_field1e4); F("spx", m->m_field1e8.x); F("spy", m->m_field1e8.y); F("spz", m->m_field1e8.z);
        F("aim", m->m_field1f4);
        B("paint", m->m_field248); B("upd", m->m_field249); B("done", m->m_field24a);
        B("f24b", m->m_field24b); B("f24c", m->m_field24c); B("f24d", m->m_field24d);
        B("load", m->m_field0bf); B("f0bc", m->m_field0bc); B("f0bd", m->m_field0bd); B("f0be", m->m_field0be);
        B("sayall", m->m_field0b0); B("sayteam", m->m_field0b1); B("saysquad", m->m_field0b2);
        B("c089", m->m_field089); B("fe6", m->m_field0e6); B("fe7", m->m_field0e7);
        B("ren", m->m_field0e5); B("cre", m->m_field0e4);
        S("sqtxt", m->m_field0c0);
        B("sat", m->m_field2c0); B("art", m->m_field2c1); B("uav", m->m_field2c2);
        F("sav", m->m_field2c4); F("aav", m->m_field2c8); F("uavav", m->m_field2cc); F("vdav", m->m_field2d0);
        B("f228", m->m_field228); B("f229", m->m_field229); B("f22a", m->m_field22a);
        F("f22c", m->m_field22c); B("f230", m->m_field230);
        B("f2b0", m->m_field2b0); F("f2b4", m->m_field2b4); F("f2b8", m->m_field2b8); F("f2bc", m->m_field2bc);
        B("f240", m->m_field240); B("f241", m->m_field241); B("f242", m->m_field242); I("f244", m->m_field244);
        I("f25c", m->m_field25c); I("f260", m->m_field260);
        F("f264", m->m_field264); F("f268", m->m_field268); F("f26c", m->m_field26c);
        F("o0x", m->m_order.points[0].x); F("o0y", m->m_order.points[0].y); F("o0z", m->m_order.points[0].z);
        F("o1x", m->m_order.points[1].x); F("o1y", m->m_order.points[1].y); F("o1z", m->m_order.points[1].z);
        F("o2x", m->m_order.points[2].x); F("o2y", m->m_order.points[2].y); F("o2z", m->m_order.points[2].z);
        F("f350", m->m_field350); F("f354", m->m_field354); F("f358", m->m_field358); B("f35c", m->m_field35c);
        F("f2a4", m->m_field2a4); F("f2ac", m->m_field2ac);
        F("f2d4", m->m_field2d4); F("f2d8", m->m_field2d8);
        I("f2ec", m->m_field2ec); B("f2f4", m->m_field2f4); B("f2f5", m->m_field2f5); F("f2f8", m->m_field2f8);
        B("f2fc", m->m_field2fc); F("f300", m->m_field300); S("s304", m->m_field304);
        B("f320", m->m_field320); I("f324", m->m_field324); I("f328", m->m_field328);
        I("f084", m->m_field084); B("f088", m->m_field088);
        B("adon", alog(adapter).bools["CommanderShow"]); I("adc", al.modeCalls); I("adm", al.hudMode);
        I("e0", tok(m->m_field0b4[0])); I("e1", tok(m->m_field0b4[1])); I("e2", tok(m->m_field0e0));
        I("d0", tok(m->m_field0a8[0])); I("d1", tok(m->m_field0dc)); I("d2", tok(m->m_field0a8[1]));
        S("atlas", joinList(m->getAtlasList())); S("queued", joinList(m->m_field2e0));
        S("ignored", joinInts(m->m_field0e8));
        I("oid", m->m_order.orderId); I("onet", (long long)m->m_order.targetNetId); B("oflag", m->m_order.flag2C);
        std::string evs;
        for (size_t i = 0; i < rec->calls.size(); ++i)
        {
            if (i) evs += ";";
            char b[128]; std::snprintf(b, sizeof b, "%d:%u:%s", rec->calls[i].cat, rec->calls[i].id, rec->calls[i].name.c_str());
            evs += b;
        }
        S("ev", evs);
        for (int i = 0; i < 5; ++i)
        {
            char k[16];
            std::snprintf(k, sizeof k, "r%de", i + 1); B(k, radios[i].m_enabled);
            std::snprintf(k, sizeof k, "r%da", i + 1); B(k, radios[i].m_active);
            std::snprintf(k, sizeof k, "r%dn", i + 1); I(k, radioResets[&radios[i]]);
        }
        I("o_system", ownerTok(m->ref2System));
        I("o_map", ownerTok(m->hudMap)); I("o_builder", ownerTok(m->m_field0fc));
        I("o_question", ownerTok(m->m_field100)); I("o_adapter", adapterTok());
        I("o_kit", ownerTok(m->m_field11c)); I("o_score", ownerTok(m->m_field120));
        I("o_voip", ownerTok(m->m_field124)); I("o_votemap", ownerTok(m->m_field128));
        I("o_ammo", ownerTok(m->hudAmmo)); I("o_vehinfo", ownerTok(m->hudVehicleInformation));
        I("o_loading", ownerTok(m->m_field134)); I("o_squad", ownerTok(m->m_field138));
        I("o_commander", ownerTok(m->m_field13c)); I("o_chatleft", ownerTok(m->m_field140));
        I("o_chat", ownerTok(m->hudChat)); I("o_messages", ownerTok(m->m_field148));
        I("o_init", ownerTok(m->m_field14c));
        I("o_rinf", radioTok(m->m_field108)); I("o_rveh", radioTok(m->m_field10c));
        I("o_rsq", radioTok(m->m_field110)); I("o_rlead", radioTok(m->m_field114));
        I("o_rcom", radioTok(m->m_field118));
        return o.str();
    }
};
float parseF(const std::string& s) { return std::strtof(s.c_str(), nullptr); }
}

int main(int argc, char** argv)
{
    if (argc < 2) { std::fprintf(stderr, "usage: D6 <script>\n"); return 2; }
    std::ifstream in(argv[1]);
    std::string line;
    Driver d;
    while (std::getline(in, line))
    {
        if (line.empty()) continue;
        std::istringstream is(line);
        std::vector<std::string> w; std::string x;
        while (is >> x) w.push_back(x);
        const std::string& op = w[0];
        std::string ret = "-";
        if (op == "new") { d.fresh(); }
        else if (op == "owner")
        {
            const std::string& k = w[1]; unsigned t = unsigned(std::stoul(w[2]));
            BF2HudManager* m = d.m;
            if (k == "system") m->ref2System = reinterpret_cast<menu::Ref2System*>(uintptr_t(t));
            else if (k == "map") m->hudMap = reinterpret_cast<HudMap*>(uintptr_t(t));
            else if (k == "builder") m->m_field0fc = reinterpret_cast<Bf2HudBuilder*>(uintptr_t(t));
            else if (k == "question") m->m_field100 = reinterpret_cast<HudQuestionManager*>(uintptr_t(t));
            else if (k == "adapter") m->m_field104 = t ? d.adapter : nullptr;
            else if (k == "kit") m->m_field11c = reinterpret_cast<HudKitSelection*>(uintptr_t(t));
            else if (k == "score") m->m_field120 = reinterpret_cast<HudScoreboard*>(uintptr_t(t));
            else if (k == "voip") m->m_field124 = reinterpret_cast<HudVoip*>(uintptr_t(t));
            else if (k == "votemap") m->m_field128 = reinterpret_cast<HudVoteMap*>(uintptr_t(t));
            else if (k == "ammo") m->hudAmmo = reinterpret_cast<HudAmmo*>(uintptr_t(t));
            else if (k == "vehicleinfo") m->hudVehicleInformation = reinterpret_cast<HudVehicleInformation*>(uintptr_t(t));
            else if (k == "loading") m->m_field134 = reinterpret_cast<HudLoadingScreen*>(uintptr_t(t));
            else if (k == "squad") m->m_field138 = reinterpret_cast<HudSquad*>(uintptr_t(t));
            else if (k == "commander") m->m_field13c = reinterpret_cast<HudCommander*>(uintptr_t(t));
            else if (k == "chatleft") m->m_field140 = reinterpret_cast<HudChat*>(uintptr_t(t));
            else if (k == "chat") m->hudChat = reinterpret_cast<HudChat*>(uintptr_t(t));
            else if (k == "messages") m->m_field148 = reinterpret_cast<HudMessages*>(uintptr_t(t));
            else if (k == "init") m->m_field14c = reinterpret_cast<HudInitOwner*>(uintptr_t(t));
            else if (k == "radio_infantry") m->m_field108 = t ? &d.radios[t - 1] : nullptr;
            else if (k == "radio_vehicle") m->m_field10c = t ? &d.radios[t - 1] : nullptr;
            else if (k == "radio_squad") m->m_field110 = t ? &d.radios[t - 1] : nullptr;
            else if (k == "radio_leader") m->m_field114 = t ? &d.radios[t - 1] : nullptr;
            else if (k == "radio_commander") m->m_field118 = t ? &d.radios[t - 1] : nullptr;
        }
        else if (op == "ignore_add") { d.m->m_field0e8.push_back(std::stoi(w[1])); }
        else if (op == "abool") { alog(d.adapter).bools["CommanderShow"] = std::stoi(w[1]) != 0; }
        else if (op == "radio")
        {
            int i = std::stoi(w[1]) - 1;
            d.radios[i].m_enabled = std::stoi(w[2]) != 0;
            d.radios[i].m_active = std::stoi(w[3]) != 0;
        }
        else if (op == "field")
        {
            const std::string& k = w[1]; BF2HudManager* m = d.m;
            if (k == "mode") m->m_field250 = std::stoi(w[2]);
            else if (k == "prev") m->m_field254 = std::stoi(w[2]);
            else if (k == "sayall") m->m_field0b0 = std::stoi(w[2]) != 0;
            else if (k == "sayteam") m->m_field0b1 = std::stoi(w[2]) != 0;
            else if (k == "saysquad") m->m_field0b2 = std::stoi(w[2]) != 0;
            else if (k == "rename") m->m_field0e5 = std::stoi(w[2]) != 0;
            else if (k == "create") m->m_field0e4 = std::stoi(w[2]) != 0;
            else if (k == "fe6") m->m_field0e6 = std::stoi(w[2]) != 0;
            else if (k == "fe7") m->m_field0e7 = std::stoi(w[2]) != 0;
            else if (k == "paint") m->m_field248 = std::stoi(w[2]) != 0;
            else if (k == "upd") m->m_field249 = std::stoi(w[2]) != 0;
            else if (k == "loading") m->m_field0bf = std::stoi(w[2]) != 0;
            else if (k == "sqtxt") m->m_field0c0 = w[2];
            else if (k == "f2fc") m->m_field2fc = std::stoi(w[2]) != 0;
            else if (k == "c089") m->m_field089 = std::stoi(w[2]) != 0;
            else if (k == "f300") m->m_field300 = parseF(w[2]);
            else if (k == "f328") m->m_field328 = std::stoi(w[2]);
            else if (k == "f240") m->m_field240 = std::stoi(w[2]) != 0;
            else if (k == "f241") m->m_field241 = std::stoi(w[2]) != 0;
            else if (k == "f242") m->m_field242 = std::stoi(w[2]) != 0;
            else if (k == "f244") m->m_field244 = std::stoi(w[2]);
            else if (k == "f228") m->m_field228 = std::stoi(w[2]) != 0;
            else if (k == "f229") m->m_field229 = std::stoi(w[2]) != 0;
            else if (k == "f22a") m->m_field22a = std::stoi(w[2]) != 0;
            else if (k == "oid") m->m_order.orderId = std::stoi(w[2]);
            else if (k == "onet") m->m_order.targetNetId = (unsigned short)std::stoi(w[2]);
            else if (k == "oflag") m->m_order.flag2C = std::stoi(w[2]) != 0;
            else if (k == "f350") m->m_field350 = parseF(w[2]);
            else if (k == "f354") m->m_field354 = parseF(w[2]);
            else if (k == "f358") m->m_field358 = parseF(w[2]);
            else if (k == "f35c") m->m_field35c = std::stoi(w[2]) != 0;
        }
        else if (op == "viewport")
        {
            auto v = ui::MenuViewport::fit(std::stoul(w[1]), std::stoul(w[2]));
            auto s = ui::MenuViewport::bitmapScale(std::stoul(w[1]), std::stoul(w[2]));
            ret = std::to_string(v.x) + " " + std::to_string(v.y) + " " + std::to_string(v.width) + " " + std::to_string(v.height) + " " + std::to_string(s);
        }
        else if (op == "events") { d.m->registerHudEvents(); ret = join(d.rec->calls); }
        else if (op == "call")
        {
            const std::string& f = w[1]; BF2HudManager* m = d.m;
            auto arg = [&](int i) -> long long { return (int)w.size() > i ? std::stoll(w[i]) : 0; };
            auto farg = [&](int i) -> float { return (int)w.size() > i ? parseF(w[i]) : 0.0f; };
            auto b = [&](bool v) { ret = v ? "1" : "0"; };
            auto i = [&](long long v) { ret = std::to_string(v); };
            if (f == "setPointerSize") b(m->setPointerSize(arg(2), arg(3)));
            else if (f == "setCommMouseSensitivity") b(m->setCommMouseSensitivity(arg(2)));
            else if (f == "setPointerMouseSensitivity") b(m->setPointerMouseSensitivity(arg(2)));
            else if (f == "setCommPos") b(m->setCommPos(arg(2), arg(3)));
            else if (f == "setCommSize") b(m->setCommSize(arg(2), arg(3)));
            else if (f == "setCommMousePos") b(m->setCommMousePos(arg(2), arg(3)));
            else if (f == "setSpottedMenuPos") b(m->setSpottedMenuPos(arg(2), arg(3)));
            else if (f == "setSpottedMenuSize") b(m->setSpottedMenuSize(arg(2), arg(3)));
            else if (f == "setSpottedMousePos") b(m->setSpottedMousePos(arg(2), arg(3)));
            else if (f == "setMaximumNrOfCPs") { m->setMaximumNrOfCPs(arg(2)); }
            else if (f == "getMaximumNrOfCPs") i(m->getMaximumNrOfCPs());
            else if (f == "getPaint") b(m->getPaint());
            else if (f == "getUpdate") b(m->getUpdate());
            else if (f == "getEditData") i(d.tok(m->getEditData(arg(2))));
            else if (f == "getStringData") i(d.tok(m->getStringData(arg(2))));
            else if (f == "setMode") { m->setMode(arg(2), arg(3) != 0); }
            else if (f == "toggleMode") { m->toggleMode(arg(2), arg(3)); }
            else if (f == "toggleHudMode") { m->toggleHudMode(arg(2)); }
            else if (f == "isSquadMode") b(m->isSquadMode());
            else if (f == "getMode") i(m->getMode());
            else if (f == "getPreviousMode") i(m->getPreviousMode());
            else if (f == "unknown1E8") b(m->unknown1E8());
            else if (f == "isCommanderShown") b(m->isCommanderShown());
            else if (f == "wasCommanderMode") b(m->wasCommanderMode());
            else if (f == "isCommanderMode") b(m->isCommanderMode(arg(2)));
            else if (f == "isScoreboardMode") b(m->isScoreboardMode());
            else if (f == "isOrderMode") b(m->isOrderMode());
            else if (f == "setSpottedMenuActive") { m->setSpottedMenuActive(); }
            else if (f == "activateRadio") b(m->activateRadio(arg(2) ? &d.radios[arg(2) - 1] : nullptr));
            else if (f == "resetRadio") { m->resetRadio(&d.radios[arg(2) - 1]); }
            else if (f == "updateRadioMode") b(m->updateRadioMode());
            else if (f == "getFlag229") b(m->getFlag229());
            else if (f == "getFlag22A") b(m->getFlag22A());
            else if (f == "setFlagE7") { m->setFlagE7(arg(2) != 0); }
            else if (f == "isSquadRenameActive") b(m->isSquadRenameActive());
            else if (f == "setSquadRenameActive") { m->setSquadRenameActive(arg(2) != 0); }
            else if (f == "isSquadCreateActive") b(m->isSquadCreateActive());
            else if (f == "setSquadCreateActive") { m->setSquadCreateActive(arg(2) != 0); }
            else if (f == "getSquadText") ret = m->getSquadText();
            else if (f == "setFlagE6") { m->setFlagE6(arg(2) != 0); }
            else if (f == "setSatelliteEnabled") { m->setSatelliteEnabled(arg(2) != 0); }
            else if (f == "getSatelliteEnabled") b(m->getSatelliteEnabled());
            else if (f == "setUAVEnabled") { m->setUAVEnabled(arg(2) != 0); }
            else if (f == "getUAVEnabled") b(m->getUAVEnabled());
            else if (f == "setArtilleryEnabled") { m->setArtilleryEnabled(arg(2) != 0); }
            else if (f == "getArtilleryEnabled") b(m->getArtilleryEnabled());
            else if (f == "setSatelliteAvailability") { m->setSatelliteAvailability(farg(2)); }
            else if (f == "getSatelliteAvailability") ret = std::to_string(bitsf(m->getSatelliteAvailability()));
            else if (f == "setArtilleryAvailability") { m->setArtilleryAvailability(farg(2)); }
            else if (f == "getArtilleryAvailability") ret = std::to_string(bitsf(m->getArtilleryAvailability()));
            else if (f == "setUAVAvailability") { m->setUAVAvailability(farg(2)); }
            else if (f == "getUAVAvailability") ret = std::to_string(bitsf(m->getUAVAvailability()));
            else if (f == "setVehicleDropAvailability") { m->setVehicleDropAvailability(farg(2)); }
            else if (f == "getVehicleDropAvailability") ret = std::to_string(bitsf(m->getVehicleDropAvailability()));
            else if (f == "isSayAllActive") b(m->isSayAllActive());
            else if (f == "isSayTeamActive") b(m->isSayTeamActive());
            else if (f == "isSaySquadActive") b(m->isSaySquadActive());
            else if (f == "getChatFlag089") b(m->getChatFlag089());
            else if (f == "tickChatHook") { m->tickChatHook(farg(2)); }
            else if (f == "setMenuLoading") { m->setMenuLoading(arg(2) != 0); }
            else if (f == "isMenuLoading") b(m->isMenuLoading());
            else if (f == "setSpottedObjectId") { m->setSpottedObjectId((unsigned short)arg(2)); }
            else if (f == "setSpottedPosition") { m->setSpottedPosition(Vec3{farg(2), farg(3), farg(4)}); }
            else if (f == "setAimThreshold") { m->setAimThreshold(farg(2)); }
            else if (f == "updateOrderPositionColor") { m->updateOrderPositionColor(Vec3{farg(2), farg(3), farg(4)}); }
            else if (f == "unignorePlayer") { m->unignorePlayer(arg(2)); }
            else if (f == "isPlayerIgnored") b(m->isPlayerIgnored(arg(2)));
            else if (f == "setSquadOrder")
            {
                SquadOrder o;
                o.orderId = (int)arg(2); o.targetNetId = (unsigned short)arg(3);
                o.points[0] = Vec3{farg(4), farg(5), farg(6)};
                o.points[1] = Vec3{farg(7), farg(8), farg(9)};
                o.points[2] = Vec3{farg(10), farg(11), farg(12)};
                o.flag2C = arg(13) != 0;
                m->setSquadOrder(o);
            }
            else if (f == "isPointerEnabled") b(m->isPointerEnabled());
            else if (f == "disablePointer") { m->disablePointer(); }
            else if (f == "setPaint") { m->setPaint(arg(2) != 0); }
            else if (f == "setUpdate") { m->setUpdate(arg(2) != 0); }
            else if (f == "refresh") b(m->refresh());
            else if (f == "enablePointer") m->enablePointer(arg(2), arg(3));
            else if (f == "hasActiveMenu") b(m->hasActiveMenu());
            else if (f == "queueConsoleCommand") { m->queueConsoleCommand(w.size() > 2 ? w[2] : ""); }
            else if (f == "addTextureAtlas") { m->addTextureAtlas(w.size() > 2 ? w[2] : ""); }
            else if (f == "getSystem") i(d.tok(m->getSystem()));
            else if (f == "getQuestionManager") i(d.tok(m->getQuestionManager()));
            else if (f == "getBuilder") i(d.tok(m->getBuilder()));
            else if (f == "getScoreboard") i(d.tok(m->getScoreboard()));
            else if (f == "getVoip") i(d.tok(m->getVoip()));
            else if (f == "getVoteMap") i(d.tok(m->getVoteMap()));
            else if (f == "getSquadRadio") i(d.radioTok(m->getSquadRadio()));
            else if (f == "getVehicleRadio") i(d.radioTok(m->getVehicleRadio()));
            else if (f == "getInfantryRadio") i(d.radioTok(m->getInfantryRadio()));
            else if (f == "getSquadLeaderRadio") i(d.radioTok(m->getSquadLeaderRadio()));
            else if (f == "getCommanderRadio") i(d.radioTok(m->getCommanderRadio()));
            else if (f == "getKitSelection") i(d.tok(m->getKitSelection()));
            else if (f == "getInformationAdapter") i(d.adapterTok());
            else if (f == "getAmmo") i(d.tok(m->getAmmo()));
            else if (f == "getVehicleInformation") i(d.tok(m->getVehicleInformation()));
            else if (f == "getMap") i(d.tok(m->getMap()));
            else if (f == "getSquad") i(d.tok(m->getSquad()));
            else if (f == "getCommander") i(d.tok(m->getCommander()));
            else if (f == "getMessages") i(d.tok(m->getMessages()));
            else if (f == "selectBoolColor")
            {
                float r = 0, g = 0, bl = 0, a = 0;
                m->selectBoolColor(arg(2) != 0, arg(3) != 0, r, g, bl, a,
                    farg(4), farg(5), farg(6), farg(7), farg(8), farg(9), farg(10), farg(11));
                char buf[128];
                std::snprintf(buf, sizeof buf, "%u,%u,%u,%u", bitsf(r), bitsf(g), bitsf(bl), bitsf(a));
                ret = buf;
            }
            else if (f == "selectFloatColor")
            {
                float r = 0, g = 0, bl = 0, a = 0;
                float v = parseF(w.size() > 2 ? w[2] : "0"), c = parseF(w.size() > 3 ? w[3] : "0");
                m->selectFloatColor(v, c, r, g, bl, a,
                    farg(4), farg(5), farg(6), farg(7), farg(8), farg(9), farg(10), farg(11));
                char buf[128];
                std::snprintf(buf, sizeof buf, "%u,%u,%u,%u", bitsf(r), bitsf(g), bitsf(bl), bitsf(a));
                ret = buf;
            }
        }
        std::string dg = d.digest();
        std::printf("%s | %s\n", ret.c_str(), dg.c_str());
    }
    return 0;
}
