// Plays radius and distance pairs through GameLogicExplosion::getExplosionRadiusMod and prints the result's
// bits. checks/programs/check_explosion computes the same in Blood and must print the same.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "Game/GameLogic/GameLogicExplosion.h"

using namespace dice::hfe;

namespace dice {
namespace hfe {
bool isDedicated() { return false; }
}
}

int main(int, char** argv)
{
    std::ifstream script(argv[1]);
    std::string line;
    while (std::getline(script, line))
    {
        std::istringstream in(line);
        std::string a, b;
        if (!(in >> a >> b)) continue;
        const float radius = strtof(a.c_str(), 0);
        const float distance = strtof(b.c_str(), 0);
        const float value = world::GameLogicExplosion::getExplosionRadiusMod(radius, distance);
        unsigned int n;
        std::memcpy(&n, &value, 4);
        std::printf("%u\n", n);
    }
    return 0;
}
