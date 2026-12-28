// Plays a script on the game's own Kit and KitTemplate ability meter and geometry fields and prints them.
// checks/programs/check_kit plays the same script in Blood and must print the same.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "Game/Objects/Game/Kit.h"
#include "Game/Objects/Game/KitTemplate.h"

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

int main(int, char** argv)
{
    float rate = -1.0f;
    int default_geom = 0;
    int drop_geom = 1;
    KitTemplate* tpl = new KitTemplate();
    Kit* kit = new Kit(tpl);
    std::string last = "-";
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
        if (op == "rate") rate = strtof(f[1].c_str(), 0);
        else if (op == "geom" && f.size() > 2) { default_geom = atoi(f[1].c_str()); drop_geom = atoi(f[2].c_str()); }
        else if (op == "new")
        {
            tpl = new KitTemplate();
            tpl->setAbilityRestoreRate(rate);
            tpl->m_defaultGeomIndex = default_geom;
            tpl->m_dropGeom = drop_geom;
            kit = new Kit(tpl);
            last = "-";
            std::printf("K %u %d %d %d %d %u | %s\n", bits(kit->getCurrentAbility()), kit->m_chosenUnlockLevel,
                        kit->m_geomIndex, kit->m_defaultGeomIndex, kit->m_dropGeomIndex,
                        bits(kit->getAbilityUpdate()), last.c_str());
        }
        else if (op == "update")
        {
            kit->updateAbility();
            std::printf("K %u %d %d %d %d %u | %s\n", bits(kit->getCurrentAbility()), kit->m_chosenUnlockLevel,
                        kit->m_geomIndex, kit->m_defaultGeomIndex, kit->m_dropGeomIndex,
                        bits(kit->getAbilityUpdate()), last.c_str());
        }
        else if (op == "tax" && f.size() > 1)
        {
            last = kit->taxAbility(strtof(f[1].c_str(), 0)) ? "1" : "0";
            std::printf("K %u %d %d %d %d %u | %s\n", bits(kit->getCurrentAbility()), kit->m_chosenUnlockLevel,
                        kit->m_geomIndex, kit->m_defaultGeomIndex, kit->m_dropGeomIndex,
                        bits(kit->getAbilityUpdate()), last.c_str());
        }
        else if (op == "set" && f.size() > 1)
        {
            kit->setCurrentAbility(strtof(f[1].c_str(), 0));
            std::printf("K %u %d %d %d %d %u | %s\n", bits(kit->getCurrentAbility()), kit->m_chosenUnlockLevel,
                        kit->m_geomIndex, kit->m_defaultGeomIndex, kit->m_dropGeomIndex,
                        bits(kit->getAbilityUpdate()), last.c_str());
        }
    }
    return 0;
}
