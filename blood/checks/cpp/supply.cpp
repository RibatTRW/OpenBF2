// Plays a script on the game's own SupplyObject storage gauges and prints every field.
// checks/programs/check_supply plays the same script in Blood and must print the same.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "Game/IGameLogic.h"
#include "Game/Objects/Game/SupplyObject.h"
#include "Game/Objects/SupplyObjectTemplate.h"

using namespace dice::hfe;
using namespace dice::hfe::world;

namespace dice {
namespace hfe {
bool isDedicated() { return false; }
}
}

static unsigned int bits(float f)
{
    unsigned int n;
    std::memcpy(&n, &f, 4);
    return n;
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
    void* slots[256];
    Table() { for (void*& s : slots) s = reinterpret_cast<void*>(&nothing); }
    template <class M, class F> Table& on(M method, F* function)
    {
        slots[slot(method)] = reinterpret_cast<void*>(function);
        return *this;
    }
};
struct StandIn { void** table; };
template <class T> static T* as(StandIn* s) { return reinterpret_cast<T*>(s); }
static Table& logic_table()
{
    static Table t;
    t.on(&IGameLogic::isServer, +[](StandIn*) { return false; });
    return t;
}

int main(int, char** argv)
{
    static StandIn logic_obj;
    logic_obj.table = logic_table().slots;
    gameLogic = as<IGameLogic>(&logic_obj);
    SupplyObjectTemplate* tpl = new SupplyObjectTemplate();
    SupplyObject* supply = 0;
    std::ifstream script(argv[1]);
    std::string line;
    while (std::getline(script, line))
    {
        std::istringstream in(line);
        std::vector<std::string> f;
        std::string word;
        while (in >> word) f.push_back(word);
        if (f.empty()) continue;
        const std::string& op = f[0];
        if (op == "tpl" && f.size() > 7)
        {
            tpl = new SupplyObjectTemplate();
            tpl->healStorageSize = strtof(f[1].c_str(), 0);
            tpl->ammoStorageSize = strtof(f[2].c_str(), 0);
            tpl->sharedStorageSize = strtof(f[3].c_str(), 0);
            tpl->healSpeed = strtof(f[4].c_str(), 0);
            tpl->refillAmmoSpeed = strtof(f[5].c_str(), 0);
            tpl->workOnVehicles = f[6] == "1";
            tpl->workOnSoldiers = f[7] == "1";
            supply = new SupplyObject(tpl);
        }
        else if (op == "new" && f.size() > 3 && supply)
        {
            supply->m_healStorage = strtof(f[1].c_str(), 0);
            supply->m_ammoStorage = strtof(f[2].c_str(), 0);
            supply->m_sharedStorage = strtof(f[3].c_str(), 0);
        }
        else if (op == "set" && f.size() > 3 && supply)
        {
            supply->m_healStorage = strtof(f[1].c_str(), 0);
            supply->m_ammoStorage = strtof(f[2].c_str(), 0);
            supply->m_sharedStorage = strtof(f[3].c_str(), 0);
        }
        else if (op == "subh" && f.size() > 1 && supply) supply->SubtractHeal(strtof(f[1].c_str(), 0));
        else if (op == "suba" && f.size() > 1 && supply) supply->SubtractAmmo(strtof(f[1].c_str(), 0));
        else continue;
        if (op == "tpl") continue;
        std::printf("S %u %u %u %d %d %d %d %d %d\n", bits(supply->m_healStorage), bits(supply->m_ammoStorage),
                    bits(supply->m_sharedStorage), int(supply->hasHealAbility()), int(supply->hasAmmoAbility()),
                    int(supply->hasEmptyHealStorage()), int(supply->hasEmptyAmmoStorage()),
                    int(supply->getWorkOnVehicles()), int(supply->getWorkOnSoldiers()));
    }
    return 0;
}
