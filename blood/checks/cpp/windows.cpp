// Plays a script on the game's own DestroyableWindowsBundle and DestroyableWindowsBundleTemplate and prints
// the broken-window mask, each child's broken state and the effect template chosen. checks/programs/check_windows
// plays the same script in Blood and must print the same.
//
// Usage: windows <script>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "Core/Ids.h"
#include "Game/IGameLogic.h"
#include "Game/Objects/Base/SimpleObjectTemplate.h"
#include "Game/Objects/Game/DestroyableWindowsBundle.h"
#include "Game/Objects/TemplateLeaves.h"
#include "Math/LocalBoundingBox.h"
#include "Physics/ResponsePhysicsManager.h"
#include "Scene/Object/ObjectTypes/Base/ObjectTemplateManager.h"

using namespace dice::hfe;
using namespace dice::hfe::world;
using std::string;
using std::vector;

namespace dice {
namespace hfe {
namespace world {
extern ResponsePhysicsManager* responsePhysicsManager;
}
}
}

namespace dice {
namespace hfe {
bool isDedicated() { return false; }
IBase* g_geometryTemplateManager = 0;
}
}

static float from_text(const string& s) { return strtof(s.c_str(), 0); }

struct EffectTemplate : public SimpleObjectTemplate
{
    string label;
    explicit EffectTemplate(const string& n) : label(n) {}
    unsigned int getClassID() const override { return 0; }
    const string& getName() const override { return label; }
    IObject* createObject() const override { return 0; }
    void preCache() const override {}
};

static std::map<string, IObjectTemplate*> made;
static IObjectTemplate* lookup(const string& name)
{
    std::map<string, IObjectTemplate*>::iterator it = made.find(name);
    if (it != made.end()) return it->second;
    EffectTemplate* t = new EffectTemplate(name);
    made[name] = t;
    return t;
}

static int64_t nothing() { return 0; }
template <class M> static size_t slot(M method)
{
    ptrdiff_t raw[2];
    static_assert(sizeof method == sizeof raw, "a pointer to a virtual method is two words");
    memcpy(raw, &method, sizeof raw);
    return (raw[0] - 1) / 8;
}
struct Table
{
    void* slots[128];
    Table() { for (void*& s : slots) s = reinterpret_cast<void*>(&nothing); }
    template <class M, class F> Table& on(M method, F* function)
    {
        slots[slot(method)] = reinterpret_cast<void*>(function);
        return *this;
    }
};
struct StandIn { void** table; };
template <class T> static T* as(StandIn* s) { return reinterpret_cast<T*>(s); }
static Table& template_table()
{
    static Table t;
    t.on(static_cast<IObjectTemplate* (ObjectTemplateManager::*)(const string&) const>(&ObjectTemplateManager::getTemplate),
         +[](StandIn*, const string& name) -> IObjectTemplate* { return lookup(name); });
    return t;
}

static Table& response_table()
{
    static Table t;
    t.on(&ResponsePhysicsManager::addObject, +[](StandIn*, IObject*) {})
        .on(&ResponsePhysicsManager::removeObject, +[](StandIn*, IObject*) {});
    return t;
}

int main(int, char** argv)
{
    static StandIn template_obj;
    template_obj.table = template_table().slots;
    objectTemplateManager = as<ObjectTemplateManager>(&template_obj);
    static StandIn response_obj;
    response_obj.table = response_table().slots;
    responsePhysicsManager = as<ResponsePhysicsManager>(&response_obj);
    vector<DestroyableWindow*> children;
    DestroyableWindowsBundleTemplate* tpl = 0;
    DestroyableWindowsBundle* bundle = 0;
    string base = "e_destroyableWindow_";
    Vec3 sizes = { 0.2f, 1.0f, 1.8f };
    string effect = "-";
    auto show = [&]() {
        string line = "W " + std::to_string(bundle->m_states) + " " + std::to_string(bundle->m_previousStates) + " ";
        for (size_t i = 0; i < children.size(); ++i)
        {
            if (i) line += ",";
            line += std::to_string(children[i] ? children[i]->getGeometryPart() : -1);
        }
        line += ":";
        for (size_t i = 0; i < children.size(); ++i)
        {
            if (i) line += ",";
            line += children[i] && children[i]->getIsBroken() ? "1" : "0";
        }
        return line + " | " + effect;
    };
    std::ifstream script(argv[1]);
    string line;
    vector<string> out;
    while (std::getline(script, line))
    {
        std::istringstream in(line);
        vector<string> f;
        string word;
        while (in >> word) f.push_back(word);
        if (f.empty()) continue;
        const string& op = f[0];
        if (op == "name") base = f.size() > 1 ? f[1] : "";
        else if (op == "size" && f.size() > 3) sizes = { from_text(f[1]), from_text(f[2]), from_text(f[3]) };
        else if (op == "new")
        {
            tpl = new DestroyableWindowsBundleTemplate();
            tpl->effectTemplateBaseName = base;
            tpl->windowSizeVector = sizes;
            bundle = new DestroyableWindowsBundle(tpl);
            children.clear();
            effect = "-";
            out.push_back(show());
        }
        else if (op == "part" && f.size() > 1)
        {
            DestroyableWindowTemplate* wt = new DestroyableWindowTemplate();
            wt->m_geometryPart = atoi(f[1].c_str());
            DestroyableWindow* child = new DestroyableWindow(wt);
            child->m_parent = bundle;
            child->m_sibling = bundle->m_child;
            bundle->m_child = child;
            children.push_back(child);
            out.push_back(show());
        }
        else if (op == "states" && f.size() > 1)
        {
            bundle->updateStates(static_cast<unsigned int>(strtoul(f[1].c_str(), 0, 10)));
            out.push_back(show());
        }
        else if (op == "collide" && f.size() > 1)
        {
            const size_t i = static_cast<size_t>(strtoul(f[1].c_str(), 0, 10));
            if (i < children.size()) bundle->handleChildCollision(children[i]);
            out.push_back(show());
        }
        else if (op == "effect" && f.size() > 3)
        {
            LocalBoundingBox box;
            box.m_max = { from_text(f[1]), from_text(f[2]), from_text(f[3]) };
            box.calcRadius();
            IObjectTemplate* t = tpl->getEffectTemplate(box);
            effect = t ? t->getName() : "-";
            out.push_back(show());
        }
    }
    for (const string& s : out) std::printf("%s\n", s.c_str());
    return 0;
}
