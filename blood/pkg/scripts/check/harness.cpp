// The engine's own console (Code/BF2/IO/Console/Console.cpp, linked unchanged) run over the extracted
// scripts, in the order blood/pkg/scripts drives them. Only the file system and the command registry
// are stand-ins: files come from the extracted tree and every `object.method` is recorded, not run.
#include "../../../../Code/BF2/IO/Console/Console.h"
#include "../../../../Code/BF2/IO/Console/ConsoleCompiler.h"
#include "../../../../Code/BF2/IO/Console/Manager.h"
#include "../../../../Code/BF2/IO/File/File.h"
#include "../../../../Code/BF2/IO/File/FileManager.h"
#include "../../../../Code/BF2/Core/ConsoleObject.h"
#include "../../../../Code/BF2/Core/ConsoleObjects.h"
#include "../../../../Code/BF2/Core/Debug.h"
#include "../../../../Code/BF2/Core/EventManager.h"
#include "../../../../Code/BF2/Math/Vec3.h"

#include <algorithm>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <map>
#include <sstream>
#include <strings.h>
#include <sys/stat.h>
#include <vector>

using dice::hfe::Math::Vec3;

namespace {

std::string g_root;
std::map<const void*, std::string> g_open;
std::ofstream g_trace;

struct Placement { std::string tag, name; Vec3 position, rotation; int layer; };
std::vector<Placement> g_placed;
std::string g_phase;
int g_active = -1;

std::string lower(std::string s)
{
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// FileManager::open resolves `..` and ignores case; the extracted tree is lower case.
std::string normal(const std::string& path)
{
    std::vector<std::string> parts;
    std::string part;
    std::istringstream in(lower(path));
    while (std::getline(in, part, '/'))
    {
        if (part.empty() || part == ".") continue;
        if (part == "..") { if (!parts.empty()) parts.pop_back(); continue; }
        parts.push_back(part);
    }
    std::string out;
    for (const std::string& p : parts) out += (out.empty() ? "" : "/") + p;
    return out;
}

class Recorder : public dice::hfe::ConsoleObject
{
public:
    std::string object, method;
    void* getObject() const override { return nullptr; }
    const char* getObjectName() const override { return object.c_str(); }
    const char* getFunctionName() const override { return method.c_str(); }
    int getType() const override { return 0; }
    int getAccess() const override { return 3; }
    unsigned char getCategory() const override { return 0; }
    const char* getReturnType() const override { return ""; }
    const char* getArgType(int) const override { return ""; }
    int getMinNoArgs() const override { return 0; }
    int getMaxNoArgs() const override { return 100; }
    bool isActive() const override { return true; }
    bool hasRange() const override { return false; }
    std::pair<const void*, const void*> getRange() const override { return {nullptr, nullptr}; }
    std::pair<std::string, std::string> getRangeAsString() const override { return {}; }
    std::string getDeltaAsString() const override { return ""; }
    bool hasReturnValue() const override { return false; }
    bool isDynamic() const override { return false; }
    bool isSetGet() const override { return false; }
    bool hasBundledType() const override { return false; }
    std::string getTypeDescription() const override { return ""; }

    std::string execute(std::string* args, int count) override
    {
        const std::string o = lower(object), m = lower(method);
        g_trace << o << '.' << m << '\t' << normal(dice::hfe::io::mainConsole->getWorkingPath());
        for (int i = 0; i < count; ++i) g_trace << '\t' << args[i];
        g_trace << '\n';
        if (o != "object" || count < 1) return "";
        if (m == "create")
        {
            g_placed.push_back(Placement{g_phase, args[0], Vec3(), Vec3(), 0});
            g_placed.back().position.x = g_placed.back().position.y = g_placed.back().position.z = 0;
            g_placed.back().rotation = g_placed.back().position;
            g_active = static_cast<int>(g_placed.size()) - 1;
        }
        else if (g_active >= 0)
        {
            std::istringstream in(args[0]);
            if (m == "absoluteposition") in >> g_placed[g_active].position;
            else if (m == "rotation") in >> g_placed[g_active].rotation;
            else if (m == "layer") in >> g_placed[g_active].layer;
        }
        return "";
    }
};

Recorder g_recorder;

void walk(const std::string& dir, std::vector<std::string>& out)
{
    DIR* handle = opendir((g_root + "/" + dir).c_str());
    if (!handle) return;
    while (dirent* entry = readdir(handle))
    {
        if (!std::strcmp(entry->d_name, ".") || !std::strcmp(entry->d_name, "..")) continue;
        const std::string path = dir + "/" + entry->d_name;
        struct stat info;
        stat((g_root + "/" + path).c_str(), &info);
        if (S_ISDIR(info.st_mode)) walk(path, out);
        else if (path.find(".con") != std::string::npos) out.push_back(path);
    }
    closedir(handle);
}

bool run(const std::string& file, const std::string& arg1)
{
    const std::string none;
    std::string result;
    return dice::hfe::io::mainConsole->runFullAccess(file, arg1, none, none, none, none, none, none, none, result);
}

unsigned int bits(float value)
{
    unsigned int out;
    std::memcpy(&out, &value, sizeof out);
    return out;
}

} // namespace

namespace dice { namespace hfe {

// Only has to be non-null: the calls made through it are the stand-ins below, which ignore `this`.
ConsoleObjects* mainConsoleObjects = reinterpret_cast<ConsoleObjects*>(&g_recorder);
ConsoleObject* ConsoleObjects::getConsoleObject(const std::string& object, const std::string& method)
{
    g_recorder.object = object;
    g_recorder.method = method;
    return &g_recorder;
}
std::string ConsoleObjects::typeAsString(const std::string& type) const { return type; }
const ConsoleObjects::ConsoleObjectList& ConsoleObjects::getConsoleObjects() const
{
    static const ConsoleObjectList none;
    return none;
}
EventManager* eventManager = nullptr;
ConsoleObject::~ConsoleObject() {}
Debug::Debug(DebugType type, const std::string&, int line, const std::string&) : m_type(type), m_line(line) {}
Debug::~Debug() {}

namespace console {
Manager* manager = nullptr;
Object* Manager::getObjectProperty(const char*) const { return nullptr; }
}

namespace io {
FileManager* fileManager = nullptr;
void ConsoleCompiler::setWorkingDir(const std::string&) {}
void ConsoleCompiler::addLine(const std::string&) {}

File::File() {}
File::~File() { g_open.erase(this); }
bool File::open(const std::string& path, IFileSystem::FileMode, IFileSystem::FileAccess, unsigned int)
{
    std::ifstream in(g_root + "/" + normal(path), std::ios::binary);
    if (!in) return false;
    std::ostringstream content;
    content << in.rdbuf();
    g_open[this] = content.str();
    return true;
}
int File::getSize() { return static_cast<int>(g_open[this].size()); }
unsigned int File::read(void* buffer, unsigned int size)
{
    std::memcpy(buffer, g_open[this].data(), size);
    return size;
}
}

} }

// harness <root> <level> <mode> <size> <out directory>
int main(int argc, char** argv)
{
    if (argc != 6) return 2;
    g_root = argv[1];
    const std::string level = std::string("levels/") + argv[2] + "/";
    const std::string out = argv[5];
    g_trace.open(out + "/trace.tsv", std::ios::binary);
    dice::hfe::io::mainConsole->setUseRelativePaths(true);

    std::vector<std::string> scripts;
    walk("objects", scripts);
    std::sort(scripts.begin(), scripts.end(), [](const std::string& a, const std::string& b) {
        return strcasecmp(a.c_str(), b.c_str()) < 0;
    });
    g_phase = "other";
    for (const std::string& script : scripts) run(script, "");
    run(level + "init.con", "");
    g_phase = "static";
    run(level + "staticobjects.con", "");
    g_phase = "gameplay";
    g_active = -1;
    run(level + "gamemodes/" + argv[3] + "/" + argv[4] + "/gameplayobjects.con", "host");
    g_phase = "other";
    run(level + "triggerables.con", "host");

    std::ofstream placements(out + "/placements.tsv", std::ios::binary);
    for (const char* tag : {"static", "gameplay"})
        for (const Placement& p : g_placed)
            if (p.tag == tag)
                placements << p.tag << '\t' << p.name << '\t'
                           << bits(p.position.x) << '\t' << bits(p.position.y) << '\t' << bits(p.position.z) << '\t'
                           << bits(p.rotation.x) << '\t' << bits(p.rotation.y) << '\t' << bits(p.rotation.z) << '\t'
                           << p.layer << '\n';
    return 0;
}
