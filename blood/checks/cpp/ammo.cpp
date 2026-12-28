// Plays a script of calls on the game's own AmmoComp, DefaultAmmoComp, ReplenishingAmmoComp and GenericFireArm and
// prints every field after each call. checks/programs/check_ammo plays the same script in Blood and must print the same.
//
// Usage: ammo <script>
//
// The holders are plain objects with a class number. There is no player and no other weapon component.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "Core/Ids.h"
#include "Core/System.h"
#include "Game/Objects/Base/SimpleObjectTemplate.h"
#include "Game/Objects/DefaultAmmoCompTemplate.h"
#include "Game/Objects/GenericFireArmTemplate.h"
#include "Game/Objects/IWeaponObject.h"
#include "Game/Objects/Object.h"
#include "Game/Objects/ObjectLayoutAccess.h"
#include "Game/Objects/Weapons/AmmoComponents/AmmoComp.h"
#include "Game/Objects/Weapons/AmmoComponents/DefaultAmmoComp.h"
#include "Game/Objects/Weapons/AmmoComponents/ReplenishingAmmoComp.h"
#include "Game/Objects/Weapons/GenericFireArm.h"
using namespace dice::hfe;
using namespace dice::hfe::world;
typedef object_detail::LayoutAccess L;
namespace {
struct HolderKind : public SimpleObjectTemplate
{
    unsigned int id;
    explicit HolderKind(unsigned int n) : id(n) {}
    unsigned int getClassID() const override { return id; }
};
struct Gun { GenericFireArm* arm; AmmoComp* ammo; IWeaponAmmoComp* face; bool refills; };
std::vector<Gun> guns;
unsigned bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }
void show(const char* what)
{
    std::printf("%s", what);
    for (size_t i = 0; i < guns.size(); ++i)
    {
        const AmmoComp& a = *guns[i].ammo;
        int link = -1;
        for (size_t j = 0; j < guns.size(); ++j)
            if (a.m_linkedWeapon == static_cast<IWeaponObject*>(guns[j].arm)) link = int(j);
        std::printf(" |");
        for (size_t j = 0; j < a.m_magazines.size(); ++j) std::printf(" %d", a.m_magazines[j]);
        std::printf(" ; %d %u %u %u %u %u %u %u %d %d %d %d%d%d%d%d %d %d", int(a.m_byte20), a.m_acceptFireAtTick,
            a.m_changeMagAtTick, a.m_reloadDoneAtTick, a.m_lastFireTick, a.m_autoReloadStartTick, a.m_lastRefillTick,
            bits(a.m_refillCarry), a.m_reloadStepsLeft, a.m_reloadStepsTotal, int(a.m_reloadState), int(a.m_magSwapped),
            int(a.m_outOfAmmoNotified), int(a.m_signalReloadComplete), int(a.m_signalReload), int(a.m_autoReloadPending),
            link, int((L::flags(guns[i].arm) & 2u) != 0));
        if (guns[i].refills)
            std::printf(" %d%d", int(static_cast<const ReplenishingAmmoComp&>(a).m_abilityStopped),
                        int(static_cast<const ReplenishingAmmoComp&>(a).m_releaseRequired));
    }
    std::printf("\n");
}
}
long nothing() { return 0; }
int main(int, char** argv)
{
    // The object manager's lists are not part of this check: every call to it does nothing.
    static void* table[256]; for (void*& t : table) t = reinterpret_cast<void*>(&nothing);
    static void* manager[1024]; manager[0] = table;
    Object::mObjectManager = reinterpret_cast<ObjectManager*>(manager);
    std::map<int, Object*> holders;
    std::ifstream script(argv[1]);
    std::string line;
    while (std::getline(script, line))
    {
        std::istringstream in(line);
        std::string op; in >> op;
        if (op == "new") { guns.clear(); holders.clear(); WorldPref::resetTickCount(0); continue; }
        if (op == "gun")
        {
            int refills, mags, size, amount, automatic, instant, toggle, alone, holder, cls, only;
            double reload, first, last, least, change, cost; std::string name, link;
            in >> refills >> name >> link >> mags >> size >> amount >> automatic >> instant >> toggle >> alone
               >> reload >> first >> last >> least >> change >> holder >> cls >> cost >> only;
            AmmoCompTemplate* t;
            if (refills)
            {
                ReplenishingAmmoCompTemplate* r = new ReplenishingAmmoCompTemplate();
                r->setAbilityCost(float(cost)); r->setOnlyActiveWhileFiring(only != 0); t = r;
            }
            else t = new DefaultAmmoCompTemplate();
            t->setNrOfMags(mags); t->setMagSize(size); t->setReloadAmount(amount); t->setAutoReload(automatic != 0);
            t->setInstantReloadOnEnable(instant != 0); t->setToggleWhenNoAmmo(toggle != 0);
            t->setReloadWithoutPlayer(alone != 0); t->setReloadTime(float(reload)); t->setExtraReloadTimeFirst(float(first));
            t->setExtraReloadTimeLast(float(last)); t->setMinimumTimeToReload(float(least)); t->setChangeMagAt(float(change));
            if (link != "-") t->setMagLinkWeapon(link);
            GenericFireArmTemplate* kind = new GenericFireArmTemplate();
            kind->setName(name);
            Gun g; g.refills = refills != 0;
            g.arm = new GenericFireArm(kind);
            L::flags(g.arm) &= ~2u;
            g.ammo = refills ? static_cast<AmmoComp*>(new ReplenishingAmmoComp(static_cast<ReplenishingAmmoCompTemplate*>(t)))
                             : static_cast<AmmoComp*>(new DefaultAmmoComp(static_cast<DefaultAmmoCompTemplate*>(t)));
            g.face = g.ammo;
            g.ammo->m_initObject = g.arm;
            g.arm->m_ammoComp = g.face;
            if (holder >= 0)
            {
                Object*& h = holders[holder];
                if (!h) h = new Object(new HolderKind(cls == 1 ? CID_SoldierTemplate : 77));
                g.arm->m_parent = h;
                if (!h->m_child) h->m_child = g.arm;
                else { IObject* c = h->m_child; while (c->getSibling()) c = c->getSibling(); static_cast<Object*>(c)->m_sibling = g.arm; }
            }
            guns.push_back(g);
            continue;
        }
        int i, a = 0, b = 0; in >> i;
        char out[64] = "";
#define SAY(...) std::snprintf(out, sizeof out, __VA_ARGS__)
        if (op == "tick") { WorldPref::resetTickCount(unsigned(i)); continue; }
        Gun& g = guns[i]; IWeaponAmmoComp& f = *g.face;
        if (op == "init") { WeaponInitEvent e = {}; f.initComponent(e); }
        else if (op == "update") f.updateComponent(1.0f / 30.0f, 0);
        else if (op == "enable") f.enable();
        else if (op == "disable") f.disable();
        else if (op == "reload") f.reload();
        else if (op == "queue") f.queueReload();
        else if (op == "want") { in >> a; SAY("%d", f.requestReload(a != 0)); }
        else if (op == "mayfire") { in >> a >> b; SAY("%d", f.requestFire(a != 0, b != 0)); }
        else if (op == "fire") { WeaponFireEvent e; std::memset(&e, 0, sizeof e); in >> e.fireCount;
            if (!g.refills && g.ammo->m_magazines[0] == 0) SAY("empty"); else f.postFire(e); }
        else if (op == "stop") f.fireStop(false);
        else if (op == "fired") { in >> a; f.fireComplete(unsigned(a)); }
        else if (op == "refill") { double p; in >> p >> b; SAY("%u", bits(f.refillPercent(float(p), b != 0))); }
        else if (op == "give") { in >> a >> b; SAY("%u", f.refillAbsolute(unsigned(a), b != 0)); }
        else if (op == "signal") SAY("%d", f.getSignalReload());
        else if (op == "done") SAY("%d", f.getSignalReloadComplete());
        else if (op == "ask") SAY("%d%d%d%d%d%d %d %d %d %u", f.isSelectable(), f.shouldReload(), f.needsReload(), f.busy(),
            f.getIsReloading(), f.canBeRefilled(), f.getMagVectorSize(), f.getMaxNrOfMags(), int(f.getAmmo()->size()), bits(f.getAcceptDelay(false)));
        else if (op == "left") SAY("%u %u %u", bits(f.getReloadTimeLeftInPercent()), bits(f.getTotalReloadTimeLeftInPercent()), bits(f.getReloadTime()));
        else if (op == "deploy") { in >> a; g.arm->m_deployDoneTick = a; }
        else if (op == "heat") { double h; in >> h; g.arm->m_heat = float(h); }
        else if (op == "sleep") L::flags(g.arm) &= ~2u;
        else { std::fprintf(stderr, "what is %s\n", op.c_str()); return 2; }
        show(out);
    }
    return 0;
}
