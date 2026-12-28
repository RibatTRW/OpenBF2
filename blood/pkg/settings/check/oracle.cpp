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
#include "Game/VideoSettings.h"
#include "IO/Console/Console.h"
#include "IO/Input/Input.h"
#include "IO/File/FileManager.h"
#include "IO/File/UnixFileSystem.h"
#include "IO/Input/ControlMapManager.h"
#include "IO/Input/ControlMap.h"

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
    std::fprintf(stderr, "usage: oracle profile ROOT NAME OUT_DIR | oracle controls FILE OUT\n");
    return 2;
}
