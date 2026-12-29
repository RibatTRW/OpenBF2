// The C++ client's own settings classes and console bindings, run over a profile directory:
// LocalProfileManager::loadCurrentProfile reads every settings file, then getSettingsScript()
// and saveCurrentProfile() produce the files the client writes. Nothing here restates a setting.
//
//   oracle profile SCRATCH_ROOT PROFILE_NAME OUT_DIR
//
// SCRATCH_ROOT must be an existing absolute scratch directory; it becomes XDG_DATA_HOME
// and holds OpenBF2/Profiles for the profile copy.
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>
#include <cstring>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <cstdint>
#include <map>
#include <unistd.h>
#include <sstream>
#include <string>
#include <vector>

#define private public
#include "Game/LocalProfileManager.h"
#undef private

#include "Core/ClassManager.h"
#include "Core/ConsoleObjects.h"
#include "Core/Ids.h"
#include "Core/LoadStat.h"
#include "Core/Modules.h"
#include "Core/System.h"
#include "Core/SettingsRepostitory.h"
#include "Core/StringUtil.h"
#include "Game/AudioSettings.h"
#include "Game/ControlSettings.h"
#include "Game/GameServer/ServerSettings.h"
#include "Game/GameServerSettings.h"
#include "Game/GeneralSettings.h"
#include "Game/GlobalSettings.h"
#include "Game/HapticSettings.h"
#include "Game/MapList.h"
#include "Game/Main/BF2ClientSeams.h"
#include "Game/ModInfo.h"
#include "Game/MapList.h"
#include "Game/VideoSettings.h"
#include "IO/Console/Console.h"
#include "IO/Input/Input.h"
#include "IO/File/FileManager.h"
#include "IO/File/UnixFileSystem.h"
#define private public
#include "IO/Input/ControlMapManager.h"
#include "IO/Input/ControlMap.h"
#undef private

using namespace dice::hfe;

namespace dice { namespace hfe {
// The client promotes loaded pending settings once its renderer/audio are up; these fixtures
// expose that commit so getSettingsScript reports the loaded values without a device.
struct AudioSettingsFixture {
    static bool apply_record(AudioSettings& s, AudioSettingsData& data) {
        const int index = s.m_providers.getValue(data.provider.c_str()) + (data.enableEAX ? 1 : 0);
        if (index < 0 || index >= 6) return false;
        static const int codes[6] = {6, 0, 1, 2, 3, 4};
        const int code = codes[index];
        const int quality = s.m_qualities.getValue(data.soundQuality.c_str());
        if (code != 3 && code != 4 && quality == 3)
            data.soundQuality = s.m_qualities.getName(2);
        return true;
    }
    static void commit(AudioSettings& s) {
        if (!s.m_pending.differsFrom(s.m_current)) return;
        if (apply_record(s, s.m_pending)) {
            s.m_current = s.m_pending;
            s.m_status = 0;
            return;
        }
        const bool retry = apply_record(s, s.m_current);
        s.m_status = retry ? 0 : 1;
    }
};
struct VideoSettingsFixture { static void commit(VideoSettings& s) { s.m_current = s.m_pending; } };
// Settings singletons are defined in Game/Main/BF2Engine.cpp, whose other globals the oracle
// does not link; they are plain null-initialised IBase* slots.
IBase* g_globalSettings = 0;
IBase* g_generalSettings = 0;
IBase* g_gameServerSettings = 0;
IBase* g_audioSettings = 0;
IBase* g_videoSettings = 0;
IBase* g_hapticSettings = 0;
IBase* g_controlSettings = 0;
IBase* g_localProfileManager = 0;
BF2Render* g_bf2Render = 0;
extern ClassManager* classManager;
ConsoleObjects::ConsoleObjectList& settingsConsoleObjects();
ConsoleObjects::ConsoleObjectList& localProfileConsoleObjects();
ConsoleObjects::ConsoleObjectList& mapListConsoleObjects();
namespace io {
extern IBase* controlMapManager;
ConsoleObjects::ConsoleObjectList& controlMapConsoleObjects();
ConsoleObjects::ConsoleObjectList& fileManagerConsoleObjects();
}
}}

namespace {

struct Registrar : IClassServer
{
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 1; }
    void* queryInterface(unsigned int) const override { return 0; }
    void getClassList(std::vector<ClassRegInfo>& out) override
    {
        ClassRegInfo info = { io::CID_ControlMap, "ControlMap", &io::ControlMap::create };
        out.push_back(info);
    }
    void getSingletonList(std::vector<SingletonRegInfo>&) override {}
};

std::string slurp(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

void setup()
{
    dice::hfe::classManager = new ClassManager;
    static Registrar registrar;
    dice::hfe::classManager->registerServer(&registrar);
    io::fileManager = new io::FileManager;
    io::fileManager->setBaseSystem(new io::UnixFileSystem);
    settings = new SettingsRepostitory;
    g_globalSettings = GlobalSettings::create(IID_IGlobalSettings, 0);
    g_generalSettings = GeneralSettings::create(IID_IGeneralSettings, 0);
    g_gameServerSettings = GameServerSettings::create(IID_IGameServerSettings, 0);
    g_audioSettings = AudioSettings::create(IID_IAudioSettings, 0);
    g_videoSettings = VideoSettings::create(IID_IVideoSettings, 0);
    g_hapticSettings = HapticSettings::create(IID_IHapticSettings, 0);
    g_controlSettings = ControlSettings::create(IID_IControlSettings, 0);
    g_localProfileManager = LocalProfileManager::create(IID_ILocalProfileManager, 0);
    io::controlMapManager = io::ControlMapManager::create(io::IID_IControlMapManager, 0);
    serverSettings = new ServerSettings;
    mainConsoleObjects->registerConsoleObjects(settingsConsoleObjects());
    mainConsoleObjects->registerConsoleObjects(localProfileConsoleObjects());
    mainConsoleObjects->registerConsoleObjects(mapListConsoleObjects());
    mainConsoleObjects->registerConsoleObjects(io::controlMapConsoleObjects());
    mainConsoleObjects->registerConsoleObjects(io::fileManagerConsoleObjects());
    // ModuleIO::init registers the c_* input and engine constants the profile scripts use.
    g_system = new System;
    io::ModuleIO moduleIO;
    moduleIO.init();
}

template <class T>
void dump_script(std::ofstream& out, const char* tag, T* object)
{
    out << "== " << tag << "\n";
    if (object)
        out << object->getSettingsScript();
    out << "== end\n";
}

static std::string hidden_value(const std::string& value)
{
    return std::to_string(value.size());
}

static std::string float_bits(float v)
{
    uint32_t u = 0;
    std::memcpy(&u, &v, sizeof u);
    return std::to_string(u);
}

static std::string controls_fields_text()
{
    std::ostringstream out;
    io::ControlMapManager* mgr = static_cast<io::ControlMapManager*>(io::controlMapManager);
    std::vector<io::ControlMap*> maps;
    if (mgr) {
        for (std::map<int, io::IControlMap*>::iterator it = mgr->m_byId.begin();
             it != mgr->m_byId.end(); ++it) {
            io::ControlMap* cm = dynamic_cast<io::ControlMap*>(it->second);
            if (cm) maps.push_back(cm);
        }
    }
    std::sort(maps.begin(), maps.end(), [](io::ControlMap* a, io::ControlMap* b) {
        return a->m_name < b->m_name;
    });
    for (size_t mi = 0; mi < maps.size(); ++mi) {
        const io::ControlMap* m = maps[mi];
        out << "map " << m->m_name << "\n";
        out << "tune rise=" << float_bits(m->m_buttonRiseTime)
            << " fall=" << float_bits(m->m_buttonFallTime)
            << " double=" << float_bits(m->m_doubleTapTime) << "\n";
        out << "feel invert=" << (m->m_invertMouse ? 1 : 0)
            << " mouse=" << float_bits(m->m_mouseSensitivity)
            << " keyboard=" << float_bits(m->m_keyboardSensitivity)
            << " yaw=" << float_bits(m->m_yawFactor)
            << " pitch=" << float_bits(m->m_pitchFactor)
            << " scale=";
        for (int i = 0; i < 4; ++i) {
            if (i) out << ",";
            out << float_bits(m->m_axisScale[i]);
        }
        out << "\n";
        for (std::map<int, io::AxisRemap*>::const_iterator it = m->m_axisMappings.begin();
             it != m->m_axisMappings.end(); ++it) {
            for (int slot = 0; slot < 2; ++slot) {
                const io::AxisMapping& b = slot ? it->second->alternate : it->second->primary;
                out << "axis " << it->first << " " << slot
                    << " dev=" << b.device << " kind=" << b.type << " opt=" << b.axisOptions
                    << " axis=" << b.axis << " pb=" << b.positiveButton << " nb=" << b.negativeButton
                    << " pk=" << b.positiveKey << " nk=" << b.negativeKey
                    << " f28=" << b.field28 << " f2c=" << b.field2C
                    << " f30=" << b.field30 << " f34=" << b.field34
                    << " f38=" << b.field38 << " f3c=" << b.field3C
                    << " inv=" << (b.invert ? 1 : 0) << "\n";
            }
        }
        for (std::map<int, io::TriggerRemap*>::const_iterator it = m->m_triggerMappings.begin();
             it != m->m_triggerMappings.end(); ++it) {
            for (int slot = 0; slot < 2; ++slot) {
                const io::TriggerMapping& b = slot ? it->second->alternate : it->second->primary;
                out << "trigger " << it->first << " " << slot
                    << " dev=" << b.device << " kind=" << b.type << " button=" << b.button
                    << " key=" << b.key << " opt=" << b.axisOptions << " axis=" << b.axis
                    << " threshold=" << float_bits(b.threshold) << "\n";
            }
        }
        for (size_t ui = 0; ui < m->m_unassignedTriggerMappings.size(); ++ui) {
            const io::TriggerMapping& b = *m->m_unassignedTriggerMappings[ui];
            out << "unassigned " << ui << " dev=" << b.device << " kind=" << b.type
                << " button=" << b.button << " key=" << b.key << " opt=" << b.axisOptions
                << " axis=" << b.axis << " threshold=" << float_bits(b.threshold) << "\n";
        }
    }
    std::string active;
    if (mgr && mgr->m_active) active = mgr->m_active->getName();
    out << "active " << active << "\n";
    return out.str();
}

static IBase* g_modInfoForCheck = 0;

static std::string clean_field(const std::string& s)
{
    std::string out = s;
    for (size_t i = 0; i < out.size(); ++i) {
        if (out[i] == '\n' || out[i] == '\r' || out[i] == '\t') out[i] = ' ';
    }
    return out;
}

static ModInfo* setup_for_modinfo(const std::string& root)
{
    if (chdir(root.c_str()) != 0) return 0;
    setup();
    ModInfo* mi = new ModInfo;
    if (!mi->init()) return 0;
    g_modInfoForCheck = mi;
    SingletonRegInfo reg = { "ModInfo", &g_modInfoForCheck, IID_IModInfo, CID_ModInfo, 4 };
    classManager->registerSingleton(reg);
    return mi;
}

static std::string inventory_text(ModInfo* mi)
{
    if (!mi) return "none\n";
    std::vector<std::string> lines;
    std::vector<IModInfo::Mod>* mods = mi->getModList();
    for (size_t i = 0; i < mods->size(); ++i) {
        const IModInfo::Mod& m = (*mods)[i];
        std::ostringstream head;
        head << "mod|" << clean_field(m.path) << "|" << clean_field(m.name) << "|"
             << clean_field(m.title) << "|" << clean_field(m.desc) << "|" << clean_field(m.url)
             << "|" << clean_field(m.music) << "|" << clean_field(m.logo) << "|"
             << clean_field(m.icon) << "|" << clean_field(m.version) << "|"
             << clean_field(m.importLevels) << "|" << clean_field(m.spStartupMap);
        lines.push_back(head.str());
        for (size_t g = 0; g < m.gameModes.size(); ++g) {
            lines.push_back("modmode|" + clean_field(m.path) + "|" + clean_field(m.gameModes[g]));
        }
        for (size_t k = 0; k < m.maps.size(); ++k) {
            const IModInfo::Map& map = m.maps[k];
            std::ostringstream ml;
            ml << "map|" << clean_field(m.path) << "|" << clean_field(map.path) << "|"
               << clean_field(map.name) << "|" << clean_field(map.briefing) << "|"
               << clean_field(map.briefingLocId) << "|" << clean_field(map.music) << "|"
               << (map.isNightMap ? 1 : 0) << "|" << map.gameSpyId << "|"
               << (map.plasma ? 1 : 0);
            lines.push_back(ml.str());
            for (size_t g = 0; g < map.gameModes.size(); ++g) {
                const IModInfo::GameMode& gm = map.gameModes[g];
                lines.push_back("mapmode|" + clean_field(m.path) + "|" + clean_field(map.path) + "|"
                                + clean_field(gm.name));
                for (size_t t = 0; t < gm.mapTypes.size(); ++t) {
                    const IModInfo::MapType& mt = gm.mapTypes[t];
                    std::ostringstream tl;
                    tl << "maptype|" << clean_field(m.path) << "|" << clean_field(map.path) << "|"
                       << clean_field(gm.name) << "|" << mt.players << "|"
                       << clean_field(mt.type) << "|" << clean_field(mt.locId) << "|"
                       << clean_field(mt.description) << "|" << (mt.ai ? 1 : 0);
                    lines.push_back(tl.str());
                }
            }
        }
    }
    std::sort(lines.begin(), lines.end());
    std::ostringstream out;
    for (size_t i = 0; i < lines.size(); ++i) out << lines[i] << "\n";
    return out.str();
}

static void inventory_mode(const std::string& root, const std::string& outpath)
{
    ModInfo* mi = setup_for_modinfo(root);
    std::ofstream out(outpath, std::ios::binary);
    if (!mi) { out << "none\n"; return; }
    out << inventory_text(mi);
}

static void maplist_mode(const std::string& root, const std::string& modpath,
                         const std::string& file, const std::string& outpath)
{
    ModInfo* mi = setup_for_modinfo(root);
    std::ofstream out(outpath, std::ios::binary);
    if (!mi) { out << "none\n"; return; }
    settings->stringSet("GSModDirectory", modpath);
    MapList* list = MapList::instance();
    list->m_configFile = file;
    list->load(true);
    out << "count=" << list->getMapCount() << "\n";
    out << "current=" << list->getCurrentMap() << "\n";
    out << list->formatListForConsole(true);
}

static bool safe_profile_name(const std::string& name)
{
    if (name.empty() || name == "." || name == "..") return false;
    return name.find('/') == std::string::npos && name.find('\\') == std::string::npos;
}

void profile_mode(const std::string& root, const std::string& name, const std::string& outdir)
{
    if (root.empty() || root[0] != '/') {
        std::fprintf(stderr, "oracle profile: scratch root must be absolute\n");
        return;
    }
    struct stat st;
    if (stat(root.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) {
        std::fprintf(stderr, "oracle profile: scratch root missing\n");
        return;
    }
    if (!safe_profile_name(name)) {
        std::fprintf(stderr, "oracle profile: invalid profile name\n");
        return;
    }
    setenv("XDG_DATA_HOME", root.c_str(), 1);
    setup();
    LocalProfileManager* lpm = static_cast<LocalProfileManager*>(g_localProfileManager);
    LocalProfile* current = new LocalProfile;
    current->name = name;
    lpm->m_currentProfile = current;
    const bool loaded = lpm->loadCurrentProfile();
    AudioSettingsFixture::commit(*static_cast<AudioSettings*>(g_audioSettings));
    VideoSettingsFixture::commit(*static_cast<VideoSettings*>(g_videoSettings));
    std::ofstream out(outdir + "/oracle.txt", std::ios::binary);
    out << "loaded=" << (loaded ? 1 : 0) << "\n";
    dump_script(out, "General", static_cast<GeneralSettings*>(g_generalSettings));
    dump_script(out, "Audio", static_cast<AudioSettings*>(g_audioSettings));
    dump_script(out, "Video", static_cast<VideoSettings*>(g_videoSettings));
    out << "== Controls\n" << static_cast<ControlSettings*>(g_controlSettings)->getSettingsScript() << "== end\n";
    out << "== ControlFields\n" << controls_fields_text() << "== end\n";
    out << "== Global\n" << static_cast<GlobalSettings*>(g_globalSettings)->getSettingsScript() << "== end\n";
    out << "== Profile\n";
    out << "name=" << hidden_value(lpm->getName()) << "\n";
    out << "nick=" << hidden_value(lpm->getNick()) << "\n";
    out << "gamespyNick=" << hidden_value(lpm->getGamespyNick()) << "\n";
    out << "email=" << hidden_value(lpm->getEmail()) << "\n";
    out << "password=" << hidden_value(lpm->getPassword()) << "\n";
    out << "totalPlayedTime=" << lpm->getTotalPlayedTime() << "\n";
    out << "numTimesLoggedIn=" << lpm->getNumTimesLoggedIn() << "\n";
    out << "numDemoBookmarks=" << lpm->getNumDemoBookmarks() << "\n";
    for (unsigned int i = 0; i < lpm->getNumDemoBookmarks(); ++i) {
        LocalDemoBookmark* b = lpm->getDemoBookmark(i);
        out << "bookmark=" << hidden_value(b->field00) << "|" << hidden_value(b->field1c) << "|"
            << hidden_value(b->field38) << "|" << hidden_value(b->field54) << "\n";
    }
    out << "== end\n";
    // The saved files land under XDG_DATA_HOME/OpenBF2/Profiles/<name>; compare.py reads them.
    const bool saved = lpm->saveCurrentProfile();
    out << "saved=" << (saved ? 1 : 0) << "\n";
    out.close();
}

}

// Loads one mod controls.con the way its console script runs (fresh control maps) and writes
// ControlSettings::getSettingsScript.
void controls_mode(const std::string& path, const std::string& outpath)
{
    setup();
    std::string contents = slurp(path);
    std::string ignored;
    io::mainConsole->setAccess(2);
    io::mainConsole->executeLine(contents, ignored, false, false, false, false, false);
    std::ofstream out(outpath, std::ios::binary);
    out << static_cast<ControlSettings*>(g_controlSettings)->getSettingsScript();
    out << "== ControlFields\n" << controls_fields_text() << "== end\n";
}

int main(int argc, char** argv)
{
    if (argc == 5 && std::string(argv[1]) == "profile") {
        profile_mode(argv[2], argv[3], argv[4]);
        return 0;
    }
    if (argc == 4 && std::string(argv[1]) == "controls") {
        controls_mode(argv[2], argv[3]);
        return 0;
    }
    if (argc == 4 && std::string(argv[1]) == "inventory") {
        inventory_mode(argv[2], argv[3]);
        return 0;
    }
    if (argc == 6 && std::string(argv[1]) == "maplist") {
        maplist_mode(argv[2], argv[3], argv[4], argv[5]);
        return 0;
    }
    std::fprintf(stderr, "usage: oracle profile ROOT NAME OUT_DIR | oracle controls FILE OUT | oracle inventory ROOT OUT | oracle maplist ROOT MOD FILE OUT\n");
    return 2;
}
