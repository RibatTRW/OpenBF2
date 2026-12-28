// Runs the scripted host walk against the C++ SwiffHost (client image) and prints each answer.
#include "../../../../Menu/SwiffHost.h"
#include "../../../../Core/SettingsRepostitory.h"
#include "../../../../Core/StringUtil.h"
#include "../../../../Core/BuildNrUtil.h"
#include "../../../../Game/GameLogic/TicketHistory.h"
#include <cstdio>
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

std::string formatString(const char* fmt, ...) { return fmt; }
bool compareIgnoreCase(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return false;
    }
    return true;
}
void setLowerCase(std::string& s) { for (size_t i = 0; i < s.size(); ++i) if (s[i] >= 'A' && s[i] <= 'Z') s[i] += 32; }
namespace io { std::string Console::ignoredString_; }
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
std::string BuildNrUtil::getBuildNrString() { return "1.5.3153-802.0"; }
int BuildNrUtil::getNetVersionNumber() { return 0x150C5100; }
std::string BuildNrUtil::getModName() { return "bf2"; }
std::string BuildNrUtil::getServerName() { return ""; }
std::string BuildNrUtil::getOS() { return "linux"; }
}}
