// Plays a script on the game's own SupplyDepot regeneration and menu flags and prints the state.
// checks/programs/check_depot plays the same script in Blood and must print the same.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <list>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "Game/IGame.h"
#include "Game/IGameLogic.h"
#include "Game/Objects/Game/SupplyDepot.h"
#include "Scene/Object/ObjectTypes/Base/ObjectTemplateManager.h"
#include "Scene/Object/PlayerManager.h"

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

static std::map<unsigned int, IObject*> empty_pcos;
static std::list<IPlayer*> empty_players;

static Table& game_table()
{
    static Table t;
    t.on(&IGame::queryInterface, +[](StandIn*, unsigned int) -> void* { return 0; });
    return t;
}
static Table& logic_table()
{
    static Table t;
    t.on(&IGameLogic::getPcoMap, +[](StandIn*) -> std::map<unsigned int, IObject*>* { return &empty_pcos; });
    return t;
}
static Table& player_table()
{
    static Table t;
    t.on(static_cast<const std::list<IPlayer*>& (PlayerManager::*)()>(&PlayerManager::getPlayers),
         +[](StandIn*) -> const std::list<IPlayer*>& { return empty_players; });
    return t;
}
static Table& template_table()
{
    static Table t;
    t.on(static_cast<IObjectTemplate* (ObjectTemplateManager::*)(const std::string&) const>(
             &ObjectTemplateManager::getTemplate),
         +[](StandIn*, const std::string&) -> IObjectTemplate* { return 0; });
    return t;
}

int main(int, char** argv)
{
    static StandIn game_obj, logic_obj, player_obj, template_obj;
    game_obj.table = game_table().slots;
    logic_obj.table = logic_table().slots;
    player_obj.table = player_table().slots;
    template_obj.table = template_table().slots;
    game = as<IGame>(&game_obj);
    gameLogic = as<IGameLogic>(&logic_obj);
    playerManager = as<PlayerManager>(&player_obj);
    objectTemplateManager = as<ObjectTemplateManager>(&template_obj);

    SupplyDepotTemplate* tpl = 0;
    SupplyDepot* depot = 0;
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
            tpl = new SupplyDepotTemplate();
            tpl->m_workOnSoldiers = f[5] == "1";
            tpl->m_workOnVehicles = f[6] == "1";
            tpl->m_team = atoi(f[7].c_str());
            tpl->m_healRate = strtof(f[3].c_str(), 0);
            tpl->m_healthRegeneration = strtof(f[4].c_str(), 0);
            depot = 0;
        }
        else if (op == "a" && f.size() > 4 && tpl)
        {
            tpl->addAmmoType(atoi(f[1].c_str()), atoi(f[2].c_str()), strtof(f[3].c_str(), 0),
                             strtof(f[4].c_str(), 0));
        }
        else if (op == "r" && f.size() > 3 && tpl)
        {
            tpl->addVehicleType("", atoi(f[1].c_str()), strtof(f[2].c_str(), 0),
                                strtof(f[3].c_str(), 0));
        }
        else if (op == "health" && f.size() > 3 && tpl)
        {
            tpl->setHealth(atoi(f[1].c_str()), strtof(f[2].c_str(), 0), strtof(f[3].c_str(), 0));
        }
        else if (op == "mk" && tpl)
        {
            depot = new SupplyDepot(tpl);
            depot->m_healthToGive = 0.0f;
        }
        else if (op == "meta" && depot)
        {
            std::printf("M %d %d %d %d %d\n", int(depot->getWorkOnVehicles()), int(depot->getWorkOnSoldiers()),
                        int(depot->isHealing()), int(depot->isRepairing()), int(depot->isReloading()));
        }
        else if (op == "vid" && f.size() > 1 && depot)
            depot->m_vehicleIds.push_back(static_cast<unsigned int>(strtoul(f[1].c_str(), 0, 10)));
        else if (op == "vtest" && f.size() > 1 && depot)
            std::printf("V %d\n", int(depot->hasVehicleType(static_cast<unsigned int>(strtoul(f[1].c_str(), 0, 10)))));
        else if (op == "set" && f.size() > 3 && depot)
        {
            const size_t i = static_cast<size_t>(atoi(f[1].c_str()));
            if (i < depot->m_ammo.size())
            {
                depot->m_ammo[i] = strtof(f[2].c_str(), 0);
                depot->m_ammoTime[i] = strtof(f[3].c_str(), 0);
            }
        }
        else if (op == "seth" && f.size() > 1 && depot) depot->m_health = strtof(f[1].c_str(), 0);
        else if (op == "setr" && f.size() > 2 && depot)
        {
            const size_t i = static_cast<size_t>(atoi(f[1].c_str()));
            if (i < depot->m_repair.size()) depot->m_repair[i] = strtof(f[2].c_str(), 0);
        }
        else if (op == "update" && f.size() > 1 && depot)
        {
            depot->update(strtof(f[1].c_str(), 0));
            std::ostringstream out;
            out << "D " << depot->m_team;
            for (size_t i = 0; i < depot->m_ammo.size(); ++i)
                out << ' ' << bits(depot->m_ammo[i]) << ' ' << bits(depot->m_ammoTime[i]) << ' '
                    << depot->m_ammoToGive[i];
            out << ' ' << bits(depot->m_health) << ' ' << bits(depot->m_healthToGive);
            for (size_t i = 0; i < depot->m_repair.size(); ++i) out << ' ' << bits(depot->m_repair[i]);
            out << ' ' << int(depot->m_hasAmmo) << ' ' << int(depot->m_hasHeal) << ' ' << int(depot->m_hasRepair);
            std::printf("%s\n", out.str().c_str());
        }
    }
    return 0;
}
