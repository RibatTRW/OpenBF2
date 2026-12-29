// The engine's own choice of moving shadows, played with the script parts/shadows.py writes: buildShadowCandidateSet,
// calculateDirectionalShadowMatrix, buildDirectionalCasterFrustum, buildDirectionalRecord, the followers and
// finalizeShadowRecords, in the order of renderDirectionalShadowMaps, without its drawing. The object grid is the
// engine's QuadTreeCuller and the walk over mounted parts its ObjectManager; only the things in them are made up.
// Built with -fno-access-control, and linked leaving out what these calls never reach.
#include "light_manager.h"
#include "Scene/Object/QuadTreeCuller.h"

struct Mesh {                                        // a geometry: its vtable, then what the check gives it
    void** table;
    void* templateTable;
    unsigned int kind;
    bool water, roundInCover, roundInMatrix;
    world::IObject* owner;
};
struct Hull { void** table; LocalBoundingBox box; };
struct Body {                                        // begins as the engine's IObject, which reads its own fields
    alignas(16) unsigned char object[sizeof(world::IObject)];
    Mat4 place;
    float radius;
    bool solid;
    uint32_t name;
    Mesh mesh;
    Hull hull;
    world::IObject* it() { return reinterpret_cast<world::IObject*>(object); }
};

static Frustum cameraVolume;
static Mat4 cameraPlace, worldToCamera;
static std::vector<Body*> movers, standing;
static Fake view, grid, players, bodyKind, meshKind, meshTemplate, hullKind, scriptKind;
static world::QuadTreeCuller* tree;
struct ScriptObject { void** table; unsigned int flags; };

static Body& self(const void* p) { return *static_cast<Body*>(const_cast<void*>(p)); }
static const Vec3& bodyPosition(const void* p) { return *reinterpret_cast<const Vec3*>(&self(p).place.m[12]); }
static const Mat4& bodyPlace(const void* p) { return self(p).place; }
static float bodyRadius(const void* p) { return self(p).radius; }
static bool bodySolid(const void* p, int) { return self(p).solid; }
static world::IObject* bodyChild(const void* p) { return world::object_detail::LayoutAccess::child(self(p).it()); }
static unsigned int scriptFlags(const void* p) { return static_cast<const ScriptObject*>(p)->flags; }
static bool hullLod(void* p, int) { (void)p; return true; }
static const LocalBoundingBox* hullBox(void* p, int) { return &static_cast<Hull*>(p)->box; }
static void* meshTemplateOf(void* p) { return &static_cast<Mesh*>(p)->templateTable; }
static Mesh& ofTemplate(const void* p) { return *reinterpret_cast<Mesh*>(static_cast<char*>(const_cast<void*>(p)) - offsetof(Mesh, templateTable)); }
static unsigned int meshClass(const void* p) { return ofTemplate(p).kind; }
static bool meshWater(const void* p) { return ofTemplate(p).water; }
static bool meshRoundInCover(void* p) { return ofTemplate(p).roundInCover; }
static bool meshRoundInMatrix(void* p) { return ofTemplate(p).roundInMatrix; }
static void* meshOwner(void* p) { return static_cast<Mesh*>(p)->owner; }
static void nothing() {}

static Frustum* viewFrustum(void*) { return &cameraVolume; }
static Mat4* viewMatrix(void*) { return &cameraPlace; }
static Mat4* inverseView(void*) { return &worldToCamera; }
static world::IPlayer* noPlayer(void*) { return 0; }

// The tree lists things by its cells and the Blood port by number, and the boxes are fitted in that order.
static bool byName(world::IObject* a, world::IObject* b) { return self(a).name < self(b).name; }
static void moversNear(void*, const Vec3& centre, float radius, std::vector<world::IObject*>& out, LocalBoundingBox*,
                       world::ObjectPredicator* accepts, unsigned int, bool) {
    tree->getObjects(centre, radius, out, accepts);
    std::sort(out.begin(), out.end(), byName);
}
static void standingIn(void*, const Frustum& volume, std::vector<world::IObject*>& out, LocalBoundingBox*,
                       world::ObjectPredicator*, unsigned int, bool) {
    for (Body* b : standing)
        if (rendmath::frustumInside(volume, bodyPosition(b), b->radius)) out.push_back(b->it());
}
static void noMovers(void*, const Frustum&, std::vector<world::IObject*>&, LocalBoundingBox*, world::ObjectPredicator*, unsigned int, bool) {}

namespace dice { namespace hfe {
namespace dx9rend {
IRenderView* rendererGetRenderView() { return static_cast<IRenderView*>(view.object()); }
bool rendererIsExpansionPack() { return false; }
unsigned int rendererFrameOrdinal() { return 1; }
}
}}

extern void* const lightVtable[] asm("_ZTVN4dice3hfe5world11LightSourceE");
extern "C" void mountedParts() asm("_ZN4dice3hfe5world13ObjectManager15addChildrenRendEPNS1_7IObjectERSt6vectorIS4_SaIS4_EEPNS0_16LocalBoundingBoxEPNS1_15ObjectPredicatorE");

static void makeKinds() {
    bodyKind.answer(&world::IObject::getAbsolutePosition, reinterpret_cast<void*>(&bodyPosition));
    bodyKind.answer(&world::IObject::getAbsoluteTransformation, reinterpret_cast<void*>(&bodyPlace));
    bodyKind.answer(&world::IObject::getVisualBoundingRadius, reinterpret_cast<void*>(&bodyRadius));
    bodyKind.answer(&world::IObject::hasCollisionLod, reinterpret_cast<void*>(&bodySolid));
    bodyKind.answer(&world::IObject::getChild, reinterpret_cast<void*>(&bodyChild));
    scriptKind.answer(&world::IObjectTemplate::getFlags, reinterpret_cast<void*>(&scriptFlags));
    hullKind.answer(&world::ICollisionMesh::hasLod, reinterpret_cast<void*>(&hullLod));
    hullKind.answer(&world::ICollisionMesh::getBoundingBox, reinterpret_cast<void*>(&hullBox));
    // The light manager reaches a geometry by the offsets of the 32-bit vtable, four bytes a slot.
    meshKind.slots[0x38 / 4] = reinterpret_cast<void*>(&meshTemplateOf);
    meshKind.slots[0x24 / 4] = reinterpret_cast<void*>(&nothing);
    meshKind.slots[0xA0 / 4] = meshKind.slots[0xA4 / 4] = reinterpret_cast<void*>(&meshOwner);
    meshKind.slots[0xAC / 4] = reinterpret_cast<void*>(&nothing);
    meshTemplate.answer(&geom::IGeometryTemplate::getClassId, reinterpret_cast<void*>(&meshClass));
    meshTemplate.answer(&geom::IGeometryTemplate::isWater, reinterpret_cast<void*>(&meshWater));
    meshTemplate.answer(&geom::IGeometryTemplate::slot_0x94, reinterpret_cast<void*>(&meshRoundInCover));
    meshTemplate.answer(&geom::IGeometryTemplate::slot_0x9C, reinterpret_cast<void*>(&meshRoundInMatrix));
    view.answer(&dx9rend::IRenderView::getFrustumPtr, reinterpret_cast<void*>(&viewFrustum));
    view.answer(&dx9rend::IRenderView::getViewMatrixPtr, reinterpret_cast<void*>(&viewMatrix));
    view.answer(&dx9rend::IRenderView::getInverseViewMatrixPtr, reinterpret_cast<void*>(&inverseView));
    typedef void (world::ObjectManager::*Ball)(const Vec3&, float, std::vector<world::IObject*>&, LocalBoundingBox*, world::ObjectPredicator*, unsigned int, bool);
    typedef void (world::ObjectManager::*Cone)(const Frustum&, std::vector<world::IObject*>&, LocalBoundingBox*, world::ObjectPredicator*, unsigned int, bool);
    typedef void (world::ObjectManager::*Parts)(world::IObject*, std::vector<world::IObject*>&, LocalBoundingBox*, world::ObjectPredicator*);
    grid.answer(static_cast<Ball>(&world::ObjectManager::getDynamicObjectsFromGridRend), reinterpret_cast<void*>(&moversNear));
    grid.answer(static_cast<Cone>(&world::ObjectManager::getDynamicObjectsFromGridRend), reinterpret_cast<void*>(&noMovers));
    grid.answer(static_cast<Cone>(&world::ObjectManager::getStaticObjectsFromGridRend), reinterpret_cast<void*>(&standingIn));
    grid.answer(static_cast<Parts>(&world::ObjectManager::addChildrenRend), reinterpret_cast<void*>(&mountedParts));
    players.answer(&world::PlayerManager::getLocalHumanPlayer, reinterpret_cast<void*>(&noPlayer));
    objectManager = reinterpret_cast<decltype(objectManager)>(grid.object());
    playerManager = reinterpret_cast<decltype(playerManager)>(players.object());
    dx9rend::g_rendererBase = reinterpret_cast<decltype(dx9rend::g_rendererBase)>(view.object());
}

enum { CASTS = 1, SEEN = 2, OFF = 4, MESH = 8, SOLID = 16, WATER = 32, ROUND_IN_COVER = 64, ROUND_IN_MATRIX = 128, ROUND = 256 };

static Body* newBody(uint32_t name) {
    typedef world::object_detail::LayoutAccess Layout;
    Body* const b = static_cast<Body*>(take(sizeof(Body)));
    *reinterpret_cast<void***>(b->object) = bodyKind.table;
    const uint32_t has = word();
    b->name = name;
    b->radius = number();
    read(b->place);
    b->solid = (has & SOLID) != 0;
    b->hull.table = hullKind.table;
    new (&b->hull.box) LocalBoundingBox();
    read(b->hull.box.m_min);
    read(b->hull.box.m_max);
    b->mesh.table = meshKind.table;
    b->mesh.templateTable = meshTemplate.table;
    b->mesh.kind = geom::kBundledMeshReflectionType;
    b->mesh.water = (has & WATER) != 0;
    b->mesh.roundInCover = (has & ROUND_IN_COVER) != 0;
    b->mesh.roundInMatrix = (has & ROUND_IN_MATRIX) != 0;
    b->mesh.owner = b->it();
    ScriptObject* const t = static_cast<ScriptObject*>(take(sizeof(ScriptObject)));
    t->table = scriptKind.table;
    t->flags = (has & CASTS) ? 0x800u : 0u;
    b->it()->m_template = reinterpret_cast<const world::IObjectTemplate*>(t);
    Layout::flags(b->it()) = ((has & OFF) ? 1u : 0u) | ((has & SEEN) ? 2u : 0u) | ((has & ROUND) ? 0x04000000u : 0u);
    if (has & MESH) Layout::geometry(b->it()) = &b->mesh;
    if (b->solid) Layout::collisionMesh(b->it()) = &b->hull;
    return b;
}

static void tell(const std::vector<world::IObject*>& list) {
    tell(static_cast<uint32_t>(list.size()));
    for (world::IObject* o : list) tell(self(o).name);
}
static void tell(const Mat4& m) { for (float f : m.m) tell(f); }

int main(int argc, char** argv) {
    const int repeat = begin(argc, argv);
    makeKinds();
    geom::LightManager* const manager = newManager();
    world::LightSource* suns[2];
    for (world::LightSource*& light : suns) {
        light = static_cast<world::LightSource*>(take(sizeof(world::LightSource)));
        *reinterpret_cast<void* const**>(light) = lightVtable + 2;
        light->m_absoluteTransformation = Mat4::getIdentity();
    }
    geom::lm(manager).skyLight = suns[0];
    geom::lm(manager).sunLight = suns[1];
    geom::lm(manager).renderView = static_cast<dx9rend::IRenderView*>(view.object());
    long long spent = 0;
    unsigned long long asked = 0;
    const uint32_t cases = word();
    for (uint32_t at = 0; at < cases; ++at) {
        for (world::LightSource* light : suns) read(light->m_direction);
        const float fov = number(), aspect = number(), nearest = number(), farthest = number();
        read(cameraPlace);
        read(worldToCamera);
        rendmath::frustumSetPerspective(cameraVolume, fov, aspect, nearest, farthest, cameraPlace);
        movers.clear();
        standing.clear();
        tree = new world::QuadTreeCuller;
        const Vec3 middle = { 0.0f, 0.0f, 0.0f };
        tree->initQuadTree(middle, 0.0f, 32.0f, 2048.0f);
        const uint32_t moverCount = word();
        for (uint32_t i = 0; i < moverCount; ++i) {
            Body* const root = newBody(i);
            movers.push_back(root);
            std::vector<Body*> family(1, root);
            const uint32_t parts = word();
            for (uint32_t k = 0; k < parts; ++k) {
                Body* const over = family[word()];
                Body* const part = newBody(1000 * (i + 1) + k);
                world::object_detail::LayoutAccess::parent(part->it()) = over->it();
                world::object_detail::LayoutAccess::sibling(part->it()) = world::object_detail::LayoutAccess::child(over->it());
                world::object_detail::LayoutAccess::child(over->it()) = part->it();
                family.push_back(part);
            }
            tree->createObject(bodyPosition(root), root->radius, root->it());
        }
        const uint32_t standingCount = word();
        for (uint32_t i = 0; i < standingCount; ++i) standing.push_back(newBody(i));

        std::vector<geom::LightShadowRecord>& records = geom::lm(manager).directionalRecords;
        std::vector<world::IObject*>& chosen = geom::lm(manager).shadowCandidates;
        std::vector<world::IObject*>& followers = geom::lm(manager).staticShadowCasters;
        Frustum cover, shifted;
        Mat4 basis, coverMatrix, shadow;
        const auto start = std::chrono::steady_clock::now();
        for (int r = 0; r < repeat; ++r) {
            chosen.clear();
            followers.clear();
            geom::lm(manager).directionalGeometry.clear();
            geom::ShadowSweepClassifier classifier;
            geom::buildShadowCandidateSet(manager, basis, classifier);
            geom::clearShadowRecordVector(records);
            if (chosen.empty()) continue;
            shadow = geom::calculateDirectionalShadowMatrix(manager);
            geom::buildDirectionalCasterFrustum(manager, cover);
            geom::directionalCasterViewProjection(cover, coverMatrix);
            for (world::IObject* o : chosen) geom::buildDirectionalRecord(manager, o, basis, coverMatrix, shadow);
            if (records.size() != 0) {
                Frustum grown(cover);
                rendmath::frustumAssign(shifted, geom::lm(manager).shadowFrustum);
                geom::attachDirectionalFollowers(manager, shifted, grown, classifier);
            }
            geom::finalizeShadowRecords(manager);
        }
        spent += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count();
        ++asked;

        tell(geom::lm(manager).cameraFrustum);
        tell(geom::lm(manager).shadowFrustum);
        tell(chosen);
        if (chosen.empty()) continue;
        tell(shadow);
        tell(cover);
        tell(coverMatrix);
        tell(static_cast<uint32_t>(records.size()));
        for (const geom::LightShadowRecord& record : records) {
            tell(self(static_cast<Mesh*>(record.geometry)->owner).name);
            tell(record.frustum);
            tell(record.matrices[7]);
        }
        tell(followers);
    }
    return finish(argv[2], spent, asked, repeat);
}
