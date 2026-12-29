// The engine's own light manager, played with the script parts/lights.py writes. The light sources are the
// engine's LightSource.cpp and LightSourceTemplate.cpp. Only the camera, the object grid and the ray test are stood in for.
// Built with -fno-access-control, and linked leaving out what these calls never reach.
#include "light_manager.h"

struct Thing { Vec3 at; float radius; };

static Frustum cameraVolume;
static Mat4 cameraPlace;
static bool nightMap;
static std::vector<Thing> things;
static std::vector<world::LightSource*> lights;
static std::vector<float> hitAt;                     // per light, how far along the line something stands; < 0 for nothing
static Fake view, grid, players;

static Frustum* viewFrustum(void*) { return &cameraVolume; }
static Mat4* viewMatrix(void*) { return &cameraPlace; }
static world::IPlayer* noPlayer(void*) { return 0; }
static void ballQuery(void*, const Vec3& centre, float radius, std::vector<world::IObject*>& out, world::ObjectPredicator*) {
    for (Thing& t : things) {
        const float x = t.at.x - centre.x, y = t.at.y - centre.y, z = t.at.z - centre.z, reach = radius + t.radius;
        if ((x * x + y * y) + z * z < reach * reach) out.push_back(reinterpret_cast<world::IObject*>(&t));
    }
}
static void volumeQuery(void*, const Frustum& volume, std::vector<world::IObject*>& out, world::ObjectPredicator*, bool, float, float) {
    for (Thing& t : things)
        if (rendmath::frustumInside(volume, t.at, t.radius)) out.push_back(reinterpret_cast<world::IObject*>(&t));
}
static bool lineQuery(void*, world::IObject*&, Vec3& hit, Vec3&, int&, const Vec3& from, const Vec3& delta,
                      world::ObjectPredicator*, bool, bool, bool, bool, unsigned int) {
    for (size_t i = 0; i < lights.size(); ++i) {
        if (&from != &lights[i]->getAbsolutePosition()) continue;
        if (hitAt[i] < 0.0f) return false;
        hit.x = from.x + delta.x * hitAt[i];
        hit.y = from.y + delta.y * hitAt[i];
        hit.z = from.z + delta.z * hitAt[i];
        return true;
    }
    notHere();
    return false;
}

namespace dice { namespace hfe {
namespace dx9rend {
IRenderView* rendererGetRenderView() { return static_cast<IRenderView*>(view.object()); }
bool rendererIsExpansionPack() { return nightMap; }
}
}}

extern void* const lightVtable[] asm("_ZTVN4dice3hfe5world11LightSourceE");
extern void* const templateVtable[] asm("_ZTVN4dice3hfe5world19LightSourceTemplateE");

static uint32_t nameOf(const world::LightSource* light) {
    for (size_t i = 0; i < lights.size(); ++i) if (lights[i] == light) return static_cast<uint32_t>(i);
    return 0xFFFFFFFFu;
}
static void tell(const std::vector<world::LightSource*>& list) {
    tell(static_cast<uint32_t>(list.size()));
    for (const world::LightSource* light : list) tell(nameOf(light));
}
static void tell(const std::vector<geom::XpLight*>& list) {
    tell(static_cast<uint32_t>(list.size()));
    for (const geom::XpLight* light : list) { tell(nameOf(light->source)); tell(uint32_t(light->active)); tell(light->cameraDistance); }
}

static world::LightSource* newLight(geom::LightManager* manager) {
    world::LightSourceTemplate* const t = static_cast<world::LightSourceTemplate*>(take(sizeof(world::LightSourceTemplate)));
    *reinterpret_cast<void* const**>(t) = templateVtable + 2;
    world::LightSource* const light = static_cast<world::LightSource*>(take(sizeof(world::LightSource)));
    *reinterpret_cast<void* const**>(light) = lightVtable + 2;
    const uint32_t has = word();
    t->m_lightTypeEnum = static_cast<int>(has & 3);
    t->m_enabled = (has >> 2) & 1;
    t->m_flags = (has >> 3) & 1 ? 0x800u : 0u;
    t->m_isDynamic = (has >> 4) & 1;
    t->m_castsStaticShadow = (has >> 5) & 1;
    t->m_castsDynamicShadow = (has >> 6) & 1;
    t->m_selfShadows = (has >> 7) & 1;
    t->m_selfLights = (has >> 8) & 1;
    t->m_supportsGlow = (has >> 9) & 1;
    t->m_supportsEmitter = (has >> 10) & 1;
    t->m_affectLightmappedObjects = (has >> 11) & 1;
    t->m_coneAngle1 = t->m_coneAngle2 = number();
    light->world::IObject::m_template = t;
    light->m_template = t;
    light->m_attenuationRange2 = number();
    read(light->m_absoluteTransformation);
    light->m_lightManager = manager;
    light->addRef();  // the script holds each light, so taking it out never destroys it
    // What LightSource::init does once it has found the manager.
    manager->addLight(light);
    light->m_enabled = !t->getEnabled();
    light->setEnabled(t->getEnabled());
    return light;
}

int main(int argc, char** argv) {
    const int repeat = begin(argc, argv);
    view.answer(&dx9rend::IRenderView::getFrustumPtr, reinterpret_cast<void*>(&viewFrustum));
    view.answer(&dx9rend::IRenderView::getViewMatrixPtr, reinterpret_cast<void*>(&viewMatrix));
    typedef void (world::ObjectManager::*Ball)(const Vec3&, float, std::vector<world::IObject*>&, world::ObjectPredicator*);
    typedef void (world::ObjectManager::*Cone)(const Frustum&, std::vector<world::IObject*>&, world::ObjectPredicator*, bool, float, float);
    grid.answer(static_cast<Ball>(&world::ObjectManager::getObjectsFromGrid), reinterpret_cast<void*>(&ballQuery));
    grid.answer(static_cast<Cone>(&world::ObjectManager::getObjectsFromGrid), reinterpret_cast<void*>(&volumeQuery));
    grid.answer(&world::ObjectManager::intersectLine, reinterpret_cast<void*>(&lineQuery));
    players.answer(&world::PlayerManager::getLocalHumanPlayer, reinterpret_cast<void*>(&noPlayer));
    objectManager = reinterpret_cast<decltype(objectManager)>(grid.object());
    playerManager = reinterpret_cast<decltype(playerManager)>(players.object());
    world::Object::mObjectManager = static_cast<world::ObjectManager*>(deviceObject());
    world::responsePhysicsManager = static_cast<world::ResponsePhysicsManager*>(deviceObject());
    // The first gathering would register again the fixed lights that switching on has registered already, and
    // copy them for a restart of the device; neither changes a list.
    geom::g_gatherFirstCall = false;

    long long spent = 0;
    unsigned long long asked = 0;
    const uint32_t levels = word();
    for (uint32_t level = 0; level < levels; ++level) {
        nightMap = word() != 0;
        lights.clear();
        hitAt.clear();
        things.clear();
        geom::g_xpCoordinator.~XpCoordinator();
        new (&geom::g_xpCoordinator) geom::XpCoordinator();
        geom::LightManager* const manager = newManager();
        const uint32_t lightCount = word();
        for (uint32_t i = 0; i < lightCount; ++i) {
            lights.push_back(newLight(manager));
            hitAt.push_back(number());
        }
        const uint32_t thingCount = word();
        for (uint32_t i = 0; i < thingCount; ++i) {
            Thing t;
            read(t.at);
            t.radius = number();
            things.push_back(t);
        }
        const uint32_t frames = word();
        for (uint32_t frame = 0; frame < frames; ++frame) {
            const uint32_t changes = word();
            for (uint32_t i = 0; i < changes; ++i) {
                const uint32_t what = word(), which = word();
                world::LightSource* const light = lights[which];
                if (what == 0) light->setEnabled(false);
                else if (what == 1) light->setEnabled(true);
                else if (what == 2) { light->setEnabled(false); manager->removeLight(light); }
                else { light->m_absoluteTransformation.m[12] = number(); light->m_absoluteTransformation.m[13] = number(); light->m_absoluteTransformation.m[14] = number(); }
            }
            const float cull = number();
            geom::lm(manager).lightCullDistance = cull;
            const float fov = number(), aspect = number(), nearest = number(), farthest = number();
            read(cameraPlace);
            rendmath::frustumSetPerspective(cameraVolume, fov, aspect, nearest, farthest, cameraPlace);
            const auto start = std::chrono::steady_clock::now();
            for (int r = 0; r < repeat; ++r) manager->update(0.0);
            spent += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count();
            ++asked;
            tell(cameraVolume);
            tell(cameraVolume.m_boundingRadius);
            tell(geom::lm(manager).visibleLights);
            geom::updateXpCoordinator(0.0);
            tell(geom::g_xpCoordinator.staticFrame);
            tell(geom::g_xpCoordinator.dynamicFrame);
            tell(static_cast<uint32_t>(geom::g_xpCoordinator.iterationOrder.size()));
            for (const geom::XpLight* light : geom::g_xpCoordinator.iterationOrder) { tell(nameOf(light->source)); tell(uint32_t(light->active)); }
            const uint32_t questions = word();
            for (uint32_t q = 0; q < questions; ++q) {
                const uint32_t kind = word(), required = word(), forbidden = word();
                std::vector<world::LightSource*> out;
                if (kind == 0) manager->getLightsByMask(out, required, forbidden);
                else if (kind == 1) manager->getVisibleLightsByMask(out, required, forbidden);
                else {
                    Vec3 centre;
                    read(centre);
                    const float radius = number();
                    const uint32_t most = word();
                    manager->gatherLights(centre, radius, out, most, required, forbidden, kind == 3);
                }
                tell(out);
            }
        }
    }
    return finish(argv[2], spent, asked, repeat);
}
