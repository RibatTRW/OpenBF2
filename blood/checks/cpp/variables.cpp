// Prints the HUD information layer's registered variables from the real C++ HudInformationLayer
// (Code/BF2/Game/HudInformationLayer.cpp) and plays the operations in the script file.
// checks/programs/check_variables prints the same lines from blood/pkg/menu/variables.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <new>
#include <string>
#include <sstream>
#include <cwchar>
#include <cwctype>
#include <vector>
#include "Core/BuildConfig.h"
#include "Core/EventManager.h"
#include "Game/HudInformationLayer.h"
namespace dice { namespace hfe {
EventManager* eventManager = nullptr;
EventManager* frameEventManager = nullptr;
}}
using namespace dice::hfe;

namespace {
const char* overrunName(const std::string& n) {
    static const char* names[] = {"EnemyTicketsShow", "FriendlyTicketsShow", "BarTopLeftShow",
        "BarTopRightShow", "PlayerScoreShow", "Team1Selected", "Team2Selected"};
    for (const char* s : names) if (n == s) return s;
    return nullptr;
}
unsigned bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }
char typeOf(HudInformationLayer* h, int id) {
    if (h->m_bools.values.count(id)) return 'B';
    if (h->m_ints.values.count(id)) return 'I';
    if (h->m_floats.values.count(id)) return 'F';
    if (h->m_strings.values.count(id)) return 'S';
    if (h->m_wideStrings.values.count(id)) return 'W';
    return '?';
}
std::string nameOf(HudInformationLayer* h, int id) {
    for (auto& kv : h->m_names) if (kv.second == id) return kv.first;
    return "";
}
void dump(HudInformationLayer* h) {
    for (int id = 0; id < h->m_nextId; ++id) {
        std::string name = nameOf(h, id);
        char t = typeOf(h, id);
        std::printf("%d|%s|%c|", id, name.c_str(), t);
        if (t == 'B') {
            if (overrunName(name)) std::printf("ovf");
            else std::printf("%d", *h->m_bools.values[id] ? 1 : 0);
        } else if (t == 'I') std::printf("%d", *h->m_ints.values[id]);
        else if (t == 'F') std::printf("%08x", bits(*h->m_floats.values[id]));
        else if (t == 'S') std::printf("%s", *h->m_strings.values[id]);
        else if (t == 'W') {
            const wchar_t* w = *h->m_wideStrings.values[id];
            for (const wchar_t* p = w; p && *p; ++p) std::printf("%lc", (wint_t)*p);
        }
        std::printf("\n");
    }
}
// Operations that need no engine singletons. Each line is one command; the output is printed.
void ops(HudInformationLayer* h, const char* path) {
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        char buf[512]; buf[0] = 0;
        std::sscanf(line.c_str(), "%511s", buf);
        std::string op(buf);
        if (op == "findbyid") {
            int id = 0; char kind = 0;
            std::sscanf(line.c_str(), "%*s %c %d", &kind, &id);
            if (kind == 'B') { bool* v = h->getBoolById(id); std::printf("B %d %d\n", v ? 1 : 0, v ? (*v ? 1 : 0) : -1); }
            else if (kind == 'I') { int* v = h->getIntById(id); std::printf("I %d %d\n", v ? 1 : 0, v ? *v : -1); }
            else if (kind == 'F') { float* v = h->getFloatById(id); std::printf("F %d %08x\n", v ? 1 : 0, v ? bits(*v) : 0); }
            else if (kind == 'S') { const char** v = h->getStringById(id); std::printf("S %d %s\n", v ? 1 : 0, v ? *v : ""); }
            else { const wchar_t** v = h->getWideStringById(id); std::printf("W %d %d\n", v ? 1 : 0, v ? (int)std::wcslen(*v) : -1); }
        } else if (op == "findbyname") {
            std::string kind, name;
            std::istringstream in2(line); in2 >> op >> kind >> name;
            if (kind == "B") { bool* v = h->getBoolByName(name); std::printf("B %d %d\n", v ? 1 : 0, v ? (*v ? 1 : 0) : -1); }
            else if (kind == "I") { int* v = h->getIntByName(name); std::printf("I %d %d\n", v ? 1 : 0, v ? *v : -1); }
            else if (kind == "F") { float* v = h->getFloatByName(name); std::printf("F %d %08x\n", v ? 1 : 0, v ? bits(*v) : 0); }
            else if (kind == "S") { const char** v = h->getStringByName(name); std::printf("S %d %s\n", v ? 1 : 0, v ? *v : ""); }
            else { const wchar_t** v = h->getWideStringByName(name); std::printf("W %d %d\n", v ? 1 : 0, v ? (int)std::wcslen(*v) : -1); }
        } else if (op == "reset") {
            *h->getBoolByName("ShowIngameHud") = true;
            *h->getIntByName("MapZoom") = 1;
            *h->getFloatByName("FriendlyVictoryAlpha") = 1.0f;
            h->updateString(h->getStringByName("LevelTime"), "");
            h->updateWideString(h->getWideStringByName("ActiveLevel"), L"");
        } else if (op == "update") {
            char kind = 0, val[256]; val[0] = 0;
            std::sscanf(line.c_str(), "%*s %c %255[^\n]", &kind, val);
            if (kind == 'S') h->updateString(h->getStringByName("LevelTime"), val);
            else if (kind == 'W') { std::wstring w; for (const char* p = val; *p; ++p) w.push_back((wchar_t)(unsigned char)*p); h->updateWideString(h->getWideStringByName("ActiveLevel"), w.c_str()); }
            else if (kind == 'D') { h->setDeathMessage(L"died"); h->setDisconnectMessage(L"gone"); }
            else if (kind == 'd') { h->setDeathMessage(L""); h->setDisconnectMessage(L""); }
            std::printf("S %s\n", *h->getStringByName("LevelTime"));
            std::printf("W %d\n", (int)std::wcslen(*h->getWideStringByName("ActiveLevel")));
            std::printf("D %d %d\n", (int)std::wcslen(*h->getWideStringByName("DeathMessage")),
                        (int)std::wcslen(*h->getWideStringByName("DisconnectMessage")));
        } else if (op == "radius") {
            double ax, ay, az, bx, by, bz, r;
            std::sscanf(line.c_str(), "%*s %lf %lf %lf %lf %lf %lf %lf", &ax, &ay, &az, &bx, &by, &bz, &r);
            bool within = h->isWithinRadius(Math::Vec3{(float)ax,(float)ay,(float)az}, Math::Vec3{(float)bx,(float)by,(float)bz}, (float)r);
            std::printf("R %d\n", within ? 1 : 0);
        } else if (op == "blink") {
            double dt; std::sscanf(line.c_str(), "%*s %lf", &dt);
            h->updateKitUnlockBlink((float)dt);
            int f2b4 = h->m_state.field2b4;
            std::printf("K %d %d", f2b4, h->m_state.field2b0 ? 1 : 0);
            for (int i = 0; i < 7; ++i) std::printf(" %08x", bits(*h->getFloatByName("Kit" + std::to_string(i) + "UnlockBlinkAlpha")));
            std::printf("\n");
        } else if (op == "blinkarm") {
            int i = 0, on = 0, alpha = 0; std::sscanf(line.c_str(), "%*s %d %d %d", &i, &on, &alpha);
            *h->getBoolByName("KitUnlockArrow" + std::to_string(i) + "Show") = on != 0;
            *h->getFloatByName("Kit" + std::to_string(i) + "UnlockBlinkAlpha") = (float)alpha / 1.0f;
        } else if (op == "ticket") {
            int team = 0, f = 0, e = 0, fs = 0, fb = 0, eb = 0;
            std::sscanf(line.c_str(), "%*s %d %d %d %d %d %d", &team, &f, &e, &fb, &eb, &fs);
            (void)team;
            *h->getIntByName("PlayerTeam") = team;
            // Direct state writes reproduce updateTickets' score reads without a score manager.
            h->updateString(h->getStringByName("FriendlyTicketsString"), std::to_string(f).c_str());
            h->updateString(h->getStringByName("EnemyTicketsString"), std::to_string(e).c_str());
            std::printf("T %d %d\n", (int)fb, (int)eb);
        } else if (op == "set") {
            std::string kind, name, val;
            std::istringstream in2(line); in2 >> op >> kind >> name >> val;
            if (kind == "B") *h->getBoolByName(name) = (val == "1");
            else if (kind == "I") *h->getIntByName(name) = std::stoi(val);
            else if (kind == "S") h->updateString(h->getStringByName(name), val.c_str());
            else if (kind == "F") { *h->getFloatByName(name) = std::stof(val); }
        } else if (op == "get") {
            std::string kind, name;
            std::istringstream in2(line); in2 >> op >> kind >> name;
            bool* vb = h->getBoolByName(name); int* vi = h->getIntByName(name); float* vf = h->getFloatByName(name); const char** vs = h->getStringByName(name);
            if (kind == "B") std::printf("G %d\n", vb ? (*vb ? 1 : 0) : -1);
            else if (kind == "I") std::printf("G %d\n", vi ? *vi : -1);
            else if (kind == "F") std::printf("G %08x\n", vf ? bits(*vf) : 0);
            else if (kind == "S") std::printf("G %d %s\n", vs ? 1 : 0, vs ? *vs : "");
        }
    }
}
}

int main(int argc, char** argv) {
    eventManager = new EventManager();
    // Zeroed storage gives deterministic first values for fields the constructor never writes.
    void* mem = std::calloc(1, sizeof(HudInformationLayer));
    HudInformationLayer* layer = new (mem) HudInformationLayer();
    if (argc >= 2 && std::string(argv[1]) == "ops") {
        ops(layer, argv[2]);
        return 0;
    }
    dump(layer);
    return 0;
}
