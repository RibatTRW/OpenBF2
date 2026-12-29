// Plays lines of the game's scripts through the game's own console bindings, ObjectTemplateManager, template and
// component classes and NetworkableInfoManager, and prints what became of every template.
// checks/programs/check_templates plays the same lines in Blood and must print the same.
//
// Usage: templates <script>
//
// A line of the script is `object.property`, the folder of the script it came from, and the words, with a tab between
// them. The line `world` starts again from nothing; `steps` after it asks for the active template after every line.
// The bindings that set the properties of each family of templates are here too, but the script leaves their lines out.
//
// [CHOSEN, not recovered] The sound engine is the game's own null engine, but for Sound.addSound. The script console
// and the object manager are stand-ins, and Object.create makes no object: only what it does to the templates is compared.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <list>
#include <sstream>
#include <string>
#include <strings.h>
#include <vector>
#include <sys/wait.h>
#include <unistd.h>

#include "Core/ClassManager.h"
#include "Core/ConsoleObject.h"
#include "Core/ConsoleObjects.h"
#include "Core/EventManager.h"
#include "Core/Ids.h"
#include "Core/Modules.h"
#include "Game/Objects/Base/BundleTemplate.h"
#include "Game/Objects/IObjectTemplateComponent.h"
#include "Game/Objects/ObjectTemplate.h"
#include "Game/Objects/Game/SoldierTemplate.h"
#include "IO/Console/Console.h"
#include "IO/Network/NetworkableInfo.h"
#include "Scene/Object/ObjectManager.h"
#include "Scene/Object/ObjectTypes/Base/ObjectTemplateManager.h"
#include "Sound/BfSound.h"

using namespace dice::hfe;
using namespace dice::hfe::world;
using std::string;
using std::vector;

namespace dice { namespace hfe {
extern ClassManager* classManager;
extern EventManager* eventManager;
bool isDedicated() { return false; }
namespace world {
// The names of the constants belong to the scripts' own reader.
void addConstantHelper(const string&, unsigned) {}
// The soldier's skeleton and poses are not part of the list of templates.
void SoldierTemplate::initAnimation() {}
void SoldierTemplate::releaseAnimation() {}
std::list<ConsoleObject*>& objTemplBaseConsoleObjects();
std::list<ConsoleObject*>& objectManagerConsoleObjects();
}
namespace tool { std::list<ConsoleObject*>& toolObjectConsoleObjects(); }
namespace io {
OldConsole* mainConsole;
extern IBase* networkableInfoManager;
std::list<ConsoleObject*>& networkConsoleObjects();
}
}}

// A class of which only a few answers matter: every method gives an empty text, or null for the object manager.
static const string* no_text() { static const string none; return &none; }
static int64_t nothing() { return 0; }
template <class T> static T* stand_in(void* method)
{
    static void* table[200];
    static void** object = table;
    for (void*& slot : table) slot = method;
    return reinterpret_cast<T*>(&object);
}

// The null engine, but a line that adds a game sound goes to the real one, which makes a template for it. Starting the
// real one would open the sound card, so it has only the two fields that this line needs.
struct Sounds : BfSoundNull
{
    void addSound(const string& name) override
    {
        alignas(BfSound) static char memory[sizeof(BfSound)];
        static BfSound* const real = [] {
            BfSound* s = reinterpret_cast<BfSound*>(memory);
            new (&s->m_soundIds) std::map<string, int>;
            new (&s->m_sounds) std::vector<ISound*>;
            return s;
        }();
        real->BfSound::addSound(name);
    }
};

static io::INetworkableInfoManager* infos() { return reinterpret_cast<io::INetworkableInfoManager*>(io::networkableInfoManager); }

static void start()
{
    classManager = new ClassManager;
    eventManager = new EventManager;
    io::mainConsole = stand_in<io::OldConsole>(reinterpret_cast<void*>(&no_text));
    objectManager = stand_in<ObjectManager>(reinterpret_cast<void*>(&nothing));
    g_bfSound = new Sounds;
    g_soundEngine = g_nullSoundEngine;
    objectTemplateManager = new ObjectTemplateManager;
    io::networkableInfoManager = reinterpret_cast<IBase*>(new io::NetworkableInfoManager);

    IClassServer* servers[] = {new GameLogicObjTemplBaseModule, new GameLogicObjTemplFxModule, new GameLogicObjTemplVehicleModule,
                               new GameLogicObjTemplBFModule, new GameLogicCompModule, new HudCompModule, new BfSoundModule, new SpawnSystemModule};
    for (IClassServer* server : servers) classManager->registerServer(server);
    // In the order the client starts its modules, because a name with two bindings means the first.
    objectTemplateManager->registerTemplateClass(9986001u, "Sound");
    // Of the sound lines only the one that makes a template: the others set properties of sounds.
    static std::list<ConsoleObject*> sound;
    for (ConsoleObject* binding : bfSoundConsoleObjects()) if (!strcasecmp(binding->getFunctionName(), "addSound")) sound.push_back(binding);
    mainConsoleObjects->registerConsoleObjects(sound);
    objectTemplateManager->registerTemplateClass(CID_SpawnPointTemplate, "SpawnPoint");
    mainConsoleObjects->registerConsoleObjects(io::networkConsoleObjects());
    mainConsoleObjects->registerConsoleObjects(objectManagerConsoleObjects());
    mainConsoleObjects->registerConsoleObjects(tool::toolObjectConsoleObjects());
    (new GameLogicObjTemplBaseModule)->init();
    (new GameLogicObjTemplFxModule)->init();
    (new GameLogicObjTemplVehicleModule)->init();
    (new GameLogicObjTemplBFModule)->init();
}

// Which of the values that are no number a sum gives is up to the compiler, so they all print the same.
static unsigned bits(float f)
{
    if (f != f) return 0x7fc00000;
    unsigned n;
    memcpy(&n, &f, 4);
    return n;
}

static string small(string s)
{
    for (char& c : s) c = tolower(c);
    return s;
}

static void show(const Mat4& place)
{
    static const Mat4 plain = Mat4::getIdentity();
    if (!memcmp(place.m, plain.m, sizeof plain.m)) { printf("I"); return; }
    for (int i = 0; i < 16; ++i) printf(i ? ",%u" : "%u", bits(place.m[i]));
}

static void show(const IObjectTemplate* shown)
{
    if (!shown) { printf("none\n"); return; }
    ObjectTemplate* t = static_cast<ObjectTemplate*>(const_cast<IObjectTemplate*>(shown));
    BundleTemplate* bundle = static_cast<BundleTemplate*>(t->queryImplementation(CID_BundleTemplate));
    const char* kind = bundle ? "bundle" : t->queryImplementation(CID_SimpleObjectTemplate) ? "simple" : "plain";
    printf("%u %s %s %s %u '%s'", t->getId(), t->getName().c_str(), small(objectTemplateManager->getClassNameFromTemplateClassID(t->getClassID())).c_str(),
           kind, t->getFlags(), t->getNetworkableInfo().c_str());
    for (const auto& c : *t->getComponentMap()) {
        string name = "?";
        classManager->getClassName(c.second->getClassID(), name);
        printf(" %u=%s", c.first, small(name.substr(name.rfind('.') + 1)).c_str());
    }
    if (bundle)
        for (const BundleTemplate::TemplateInfo* child : bundle->m_templateInfos) {
            printf(" +%s:%d:", child->m_templateName.c_str(), child->m_inputId);
            show(child->m_transformation);
        }
    printf("\n");
}

static void show(const io::INetworkableInfo* i)
{
    if (!i) { printf("net none\n"); return; }
    printf("net %d %s %d %u %d %d\n", i->getID(), i->getName().c_str(), i->getPredictionMode(), bits(i->getBasePriority()), i->getIsUnique(),
           i->getForceNetworkableId());
}

// Object.create asks the template for an object. For that one call the template answers that it made none.
struct NoObject
{
    void* table[402];
    void*** where;
    void** kept;
    explicit NoObject(const IObjectTemplate* t) : where(reinterpret_cast<void***>(const_cast<IObjectTemplate*>(t))), kept(0)
    {
        if (!t) return;
        kept = *where;
        memcpy(table, kept - 2, 152 * sizeof(void*));
        ptrdiff_t raw[2];
        IObject* (IObjectTemplate::*method)() const = &IObjectTemplate::createObject;
        memcpy(raw, &method, sizeof raw);
        table[2 + (raw[0] - 1) / 8] = reinterpret_cast<void*>(&nothing);
        *where = table + 2;
    }
    ~NoObject() { if (kept) *where = kept; }
};

// What IO/Console/Console.cpp checks before it calls a binding: that there is one, and the number of words.
static bool play(const string& line, vector<string> words)
{
    // A decal has a rotation of its own, which is a property of the effects and not the place of a child.
    const IObjectTemplate* active = objectTemplateManager->getActiveObjectTemplate();
    if (line == "objecttemplate.setrotation" && active && static_cast<const ObjectTemplate*>(active)->getClassID() == CID_DecalTemplate)
        return false;
    const size_t dot = line.find('.');
    ConsoleObject* binding = mainConsoleObjects->getConsoleObject(line.substr(0, dot), line.substr(dot + 1));
    const int n = static_cast<int>(words.size());
    if (!binding) return false;
    const int type = binding->getType();
    if ((type == 2 && n != 0) || (type == 3 && n == 0) || ((type == 1 || type == 3) && n > 1)) return false;
    if (n < binding->getMinNoArgs() || n > binding->getMaxNoArgs()) return false;
    words.resize(10);
    if (line == "object.create") {
        std::istringstream first(words[0]);
        string name;
        first >> name;
        NoObject none(n ? objectTemplateManager->getTemplate(name) : objectTemplateManager->getActiveObjectTemplate());
        binding->execute(words.data(), n);
    } else {
        binding->execute(words.data(), n);
    }
    return true;
}

static void finish()
{
    for (const IObjectTemplate* t : objectTemplateManager->m_globalTemplateList) show(t);
    for (const auto& i : static_cast<io::NetworkableInfoManager*>(infos())->m_infoById) show(i.second);
}

// Every world is played in a process of its own, because the bindings keep the last words they read.
static void play_world(const vector<string>& lines, size_t from, size_t to)
{
    const bool steps = from < to && lines[from] == "steps";
    for (size_t at = from + steps; at < to; ++at) {
        vector<string> words;
        size_t start = 0;
        for (size_t tab; (tab = lines[at].find('\t', start)) != string::npos; start = tab + 1) words.push_back(lines[at].substr(start, tab - start));
        words.push_back(lines[at].substr(start));
        const string line = words[0];
        words.erase(words.begin(), words.begin() + std::min<size_t>(2, words.size()));
        printf("%s\n", play(line, words) ? "done" : "refused");
        if (!steps) continue;
        show(objectTemplateManager->getActiveObjectTemplate());
        show(infos()->getActiveNetworkableInfo());
    }
    finish();
}

int main(int, char** argv)
{
    std::ifstream in(argv[1]);
    vector<string> lines;
    for (string line; std::getline(in, line);) lines.push_back(line);
    start();
    for (size_t from = 0; from < lines.size();) {
        size_t to = ++from;
        while (to < lines.size() && lines[to] != "world") ++to;
        fflush(stdout);
        const pid_t child = fork();
        if (!child) {
            play_world(lines, from, to);
            fflush(stdout);
            _exit(0);
        }
        int status = 0;
        waitpid(child, &status, 0);
        if (status) { fprintf(stderr, "the world at line %zu stopped with status %d\n", from, status); return 1; }
        from = to;
    }
    return 0;
}
