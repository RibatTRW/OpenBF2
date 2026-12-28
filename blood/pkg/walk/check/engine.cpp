// Walks the C++ engine's own Soldier through a recorded scene and prints one line per tick, in the
// form `walk replay` prints. The scene format is documented in ../scene.blood.
//
// Real engine code: Soldier, SoldierPhysicsNode, SoldierResponsePhysics, ResponsePhysicsManager,
// CollisionMeshTemplate, HeightmapCluster, Heightmap, MaterialManager, BasicPhysicsSystem, Camera.
// Stand-ins, all below: the object grid looks through every placed object in placement order, the rules
// of the game are a client's that never answers, the soldier has no player, sound or animation. The
// parts of the engine left out altogether are null pointers in absent.cpp.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#define private public
#define protected public
#include "Animation/BoneAnimation/AnimationSystem.h"
#include "Animation/BoneAnimation/Skeleton.h"
#include "Core/ClassManager.h"
#include "Core/EventManager.h"
#include "Core/Ids.h"
#include "Core/SettingsRepostitory.h"
#include "Core/System.h"
#include "Game/GameLogic/GameLogic.h"
#include "Game/GameServer/ServerSettings.h"
#include "Game/Objects/Base/Camera.h"
#include "Game/Objects/Base/SimpleObjectTemplate.h"
#include "Game/Objects/Game/Soldier.h"
#include "Game/Objects/Game/SoldierHapticProfile.h"
#include "Game/Objects/Game/SoldierTemplate.h"
#include "Game/Objects/GameLogicComp/ArmorGLComp.h"
#include "Game/Objects/GameLogicComp/ArmorGLCompTemplate.h"
#include "Game/Objects/Object.h"
#include "Game/Objects/ObjectLayoutAccess.h"
#include "Game/Objects/TemplateLeaves.h"
#include "Game/Utility/Vars.h"
#include "Geom/DecalSystem/IDecalManager.h"
#include "IO/File/FileManager.h"
#include "IO/Input/PlayerInput.h"
#include "IO/Network/NetworkStats.h"
#include "IO/Stream/IStream.h"
#include "Physics/BasicPhysicsSystem.h"
#include "Physics/CollisionMesh.h"
#include "Physics/CollisionMeshTemplate.h"
#include "Physics/CollisionStats.h"
#include "Physics/Heightmap.h"
#include "Physics/HeightmapCluster.h"
#include "Physics/Material.h"
#include "Physics/MaterialManager.h"
#include "Physics/PhysicsNodeManager.h"
#include "Physics/ResponsePhysicsManager.h"
#include "Physics/SoldierPhysicsNode.h"
#include "Physics/SoldierResponse.h"
#include "Physics/StaticPhysicsNode.h"
#include "Physics/StaticResponsePhysics.h"
#include "Scene/Object/BinTreeCuller.h"
#include "Scene/Object/ObjectManager.h"
#include "Scene/Object/ObjectTypes/Base/ObjectTemplateManager.h"
#include "Scene/Object/PlayerManager.h"
#include "Scene/Object/QuadTreeCuller.h"
#include "Sound/BfSound.h"
#include "Sound/SoldierSound.h"
#undef protected
#undef private

namespace dice { namespace hfe {

bool isDedicated() { return false; }
bool ServerSettings::getNoVehicles() { return false; }
namespace world { void applyHapticProfile(IHapticSettings*, HapticProfile) {} }

namespace io { RegistredNetworkStats::RegistredNetworkStats(const std::string&, const Vec3&) {} }

// A soldier makes its own sound node; this one is silent.
SoldierSound::SoldierSound(world::Soldier* soldier) : m_soldier(soldier) {}
SoldierSound::~SoldierSound() {}
const Mat4& SoldierSound::getTransform() { return m_soldier->getAbsoluteTransformation(); }
const Math::Vec3* SoldierSound::getVelocity() { return 0; }
void SoldierSound::update(float, int*) {}
void SoldierSound::trigger3PLanding() {}
void SoldierSound::stopDrowningSound() {}

extern ClassManager* classManager;
namespace world {
extern ResponsePhysicsManager* responsePhysicsManager;
extern PhysicsNodeManager* physicsNodeManager;
extern IBase* materialManager;
extern IBase* heightmapCluster;
extern PlayerManager* playerManager;
} } }

using namespace dice::hfe;
using namespace dice::hfe::world;
typedef object_detail::LayoutAccess L;

namespace {

const float TICK = 1.0f / 30.0f;
const unsigned int ROOT = 0x01000000u, HAS_RESPONSE = 0x100u, INVERSE_STALE = 0x10000000u, RADIUS_STALE = 0x20000000u;

[[noreturn]] void unexpected(const char* what)
{
    std::fprintf(stderr, "engine: a stand-in was asked for %s\n", what);
    std::exit(3);
}

std::string bytesOf(const std::string& path)
{
    std::ifstream in(path.c_str(), std::ios::binary);
    if (!in) { std::fprintf(stderr, "engine: cannot open %s\n", path.c_str()); std::exit(2); }
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

class Bytes : public io::INonlinearStream
{
public:
    explicit Bytes(const std::string& path) : m_data(bytesOf(path)), m_at(0) {}
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 1; }
    void* queryInterface(unsigned int) const override { return 0; }
    unsigned int read(void* to, unsigned int size) override
    {
        const unsigned int left = static_cast<unsigned int>(m_data.size()) - m_at;
        const unsigned int n = size < left ? size : left;
        std::memcpy(to, m_data.data() + m_at, n);
        m_at += n;
        return n;
    }
    unsigned int write(const void*, unsigned int) override { unexpected("write"); }
    int skip(unsigned int n) override { m_at += n; return 1; }
    int getAvailableBytes() override { return static_cast<int>(m_data.size() - m_at); }
    io::IStream* clone() override { return 0; }
    bool canRead() override { return true; }
    bool canWrite() override { return false; }
    int seek(io::SeekOrigin origin, int offset) override
    {
        return io::calcSeek(origin, offset, static_cast<unsigned int>(m_data.size()), m_at);
    }
    int getPosition() override { return static_cast<int>(m_at); }
    int getSize() override { return static_cast<int>(m_data.size()); }
private:
    std::string  m_data;
    unsigned int m_at;
};

class Files : public io::FileManager
{
    io::IStream* open(const std::string& name, FileMode, FileAccess, unsigned int) override
    {
        return new Bytes(name);
    }
};

class NoDecals : public geom::IDecalManager
{
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 1; }
    void* queryInterface(unsigned int) const override { return 0; }
    void reserved10() override {}
    void* createClient(void*) override { return 0; }
    void enqueue(void*) override {}
    geom::IDecalTemplate* addTemplate(const geom::DecalTemplateString&) override { return 0; }
    void reserved20(void*) override {}
    void addInstance(void*) override {}
    void removeInstance(void*) override {}
    void resetPool() override {}
    void update(float) override {}
    void setTimeToLive(float) override {}
    float getTimeToLive() const override { return 0; }
    void setFadeDistance(float) override {}
    float getFadeDistance() const override { return 0; }
    void setStartFadePercentageOfFadeDistance(float) override {}
    float getStartFadePercentageOfFadeDistance() const override { return 0; }
    void setFadeOutAtPercentageOfTimeToLive(float) override {}
    float getFadeOutAtPercentageOfTimeToLive() const override { return 0; }
    void reserved54() override {}
};

class Classes : public ClassManager
{
    IBase* getSingleton(const std::string& name) override
    {
        if (name == "DecalManager") return new NoDecals();
        unexpected(name.c_str());
    }
    IBase* createInstance(unsigned int cid, unsigned int iid, IBase* outer) override
    {
        if (cid == CID_BinTreeCuller) return BinTreeCuller::create(iid, outer);
        if (cid == CID_QuadTreeCuller) return QuadTreeCuller::create(iid, outer);
        unexpected("a class by number");
    }
    IBase* createInstance(std::string name, unsigned int iid, IBase* outer) override
    {
        if (name == "dice.hfe.world.Heightmap") return Heightmap::create(iid, outer);
        unexpected(name.c_str());
    }
};

class Objects : public ObjectManager
{
public:
    std::vector<IObject*> placed;
    // The grid's own test of one object, QuadTreeCuller::getPosAndRadiusObjects.
    void getObjectsFromGrid(const Vec3& centre, float radius, std::vector<IObject*>& out, ObjectPredicator*) override
    {
        out.resize(0);
        for (size_t i = 0; i < placed.size(); ++i)
        {
            const Vec3& p = placed[i]->getAbsolutePosition();
            const float x = centre.x - p.x, y = centre.y - p.y, z = centre.z - p.z;
            const float reach = radius + placed[i]->getPhysicBoundingRadius();
            if (x * x + y * y + z * z < reach * reach) out.push_back(placed[i]);
        }
    }
    void getObjectsFromGrid(const Vec3&, const Vec3&, std::vector<IObject*>& out, ObjectPredicator*,
                            bool, int, bool) override
    {
        out = placed;
    }
};

class Rules : public GameLogic
{
public:
    Rules() { m_isServer = false; m_gameStatus = 1; }
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 1; }
    void* queryInterface(unsigned int) const override { return 0; }
    void runNextLevel() override { unexpected("runNextLevel"); }
    void setNextLevel(int) override { unexpected("setNextLevel"); }
    bool selectKitAndUnlockLevel(world::IPlayer*, int, int) override { unexpected("a kit"); }
    void setTicketState(unsigned int, int) override { unexpected("tickets"); }
    int getTicketState(unsigned int) override { unexpected("tickets"); }
    void setDefaultNumberOfTickets(unsigned int, unsigned int) override { unexpected("tickets"); }
    unsigned int getDefaultNumberOfTickets(unsigned int) override { unexpected("tickets"); }
    void setDefaultNumberOfTicketsEx(unsigned int, unsigned int, unsigned int) override { unexpected("tickets"); }
    unsigned int getDefaultNumberOfTicketsEx(unsigned int, unsigned int) override { unexpected("tickets"); }
    void setDefaultTimeToNextAIWave(float) override { unexpected("waves"); }
    float getDefaultTimeToNextAIWave() override { unexpected("waves"); }
    void setTicketLossAtEndPerMin(float) override { unexpected("tickets"); }
    float getTicketLossAtEndPerMin() override { unexpected("tickets"); }
    void setTicketLossPerMin(unsigned int, float) override { unexpected("tickets"); }
    float getTicketLossPerMin(unsigned int) override { unexpected("tickets"); }
    void playEffect(Vec3, const IObjectTemplate*, Vec3) override {}
    bool handleCollisionForProjectile(IObject*, IObject*, const Vec3&, const Vec3&, const Vec3&, int, int, CollisionFaceInfo*, CollisionFaceInfo*) override { unexpected("a projectile"); }
    bool handleCollisionForReplenisher(bool, IObject*, IObject*, const Vec3&, const Vec3&, const Vec3&, int, int) override { unexpected("a supply bag"); }
    bool handleCollisionForResurrecter(IObject*, IObject*, float, float, const Vec3&, const Vec3&, const Vec3&, int, int) override { unexpected("a medic"); }
    // Damage and effects of a contact; the push itself is the response's.
    void handleCollision(IObject*, IObject*, const Vec3&, const Vec3&, const Vec3&, int, int, CollisionFaceInfo*, CollisionFaceInfo*) override {}
    const std::vector<dice::hfe::world::IObject*>& spawnMultipleObjects(const IObjectTemplate*, int) override { unexpected("a spawn"); }
    IObject* spawnObject(const std::string&, Vec3, Vec3, int) override { unexpected("a spawn"); }
    IObject* spawnObject(const IObjectTemplate*, Vec3, Vec3, int) override { unexpected("a spawn"); }
    void checkPlayerTriggers(world::IPlayer*, IObject*, io::PlayerInput, bool) override { unexpected("triggers"); }
    void toggleLocalFreeCamera() override { unexpected("a free camera"); }
    TicketHistory& getTicketHistory() override { unexpected("tickets"); }
    void setTicketHistory(const TicketHistory&) override { unexpected("tickets"); }
};

class Still : public dice::anim::AnimationSystem
{
public:
    explicit Still(dice::anim::AnimationSystemTemplate& kind) : AnimationSystem(kind) {}
    void reset() override {}
    void applyOnSkeleton(dice::anim::Skeleton*, bool) override {}
    void disable(bool) override {}
    bool playTrigger(const std::string&, bool) override { return false; }
    bool playPostTrigger(const std::string&, bool) override { return false; }
    void setActiveTrigger(const std::string&, bool) override {}
    void getPlayingAnimationLength(float& length, float& time, bool) override { length = time = 0; }
    void update(IObject*, float) override {}
    void copyStateToSystem(dice::anim::IAnimationSystem*, bool) override {}
    void setTriggerPose(unsigned int) override {}
    void setTriggerMovement(float, const Vec3&, float, const Vec3&) override {}
    void syncMovementAnimations(const dice::anim::IAnimationSystem*) override {}
};

class NoAnimation : public dice::anim::AnimationSystemTemplate
{
    dice::anim::AnimationSystem* makeInstance() override { return new Still(*this); }
};

// Project Reality's numbers, the same as soldier_kind in ../main.blood.
class SoldierKind : public SoldierTemplate
{
public:
    SoldierKind()
    {
        m_skeleton1P = new dice::anim::Skeleton();
        m_skeleton3P = new dice::anim::Skeleton();
        m_animationSystem1P = new NoAnimation();
        m_animationSystem3P = new NoAnimation();
        m_sprintDissipationTime = 30.0f;
        m_sprintRecoverTime = 30.0f;
        m_sprintLimit = 0.5f;
        m_sprintLossAtJump = 0.25f;
    }
};

struct Run { int ticks; float forward, strafe, lookX, lookY; int keys; };

struct Scene
{
    std::vector<Run> runs;
    std::vector<CollisionMeshTemplate*> meshes;
    SoldierKind* kind;
    Objects* objects;
    Vec3 start;
    float yaw;
};

CollisionMeshTemplate* meshFrom(const std::string& path, const std::vector<int>& surfaces)
{
    // The steps of CollisionManager::load; an object's own mesh is the first part.
    Bytes* file = new Bytes(path);
    unsigned int head[3];
    file->read(head, 12);
    std::vector<CollisionMeshTemplate*> parts;
    bool anyFirst = false;
    for (unsigned int i = 0; i < head[2]; ++i)
    {
        parts.push_back(new CollisionMeshTemplate());
        parts[i]->setVersionToLoad(head[0], head[1]);
        if (!parts[i]->load(file, 0, true))
        {
            std::fprintf(stderr, "engine: refused %s\n", path.c_str());
            std::exit(2);
        }
        anyFirst = parts[i]->isGeomValid(0) || anyFirst;
    }
    if (!anyFirst)
        for (size_t i = 0; i < parts.size(); ++i) parts[i]->setUseCollisionAsFirstPerson();
    CollisionMeshTemplate* mesh = parts[0];
    if (!surfaces.empty())
    {
        mesh->m_materialCount = static_cast<int>(surfaces.size());
        mesh->m_materialIndex = new unsigned short[surfaces.size()];
        for (size_t i = 0; i < surfaces.size(); ++i)
            mesh->m_materialIndex[i] = static_cast<unsigned short>(surfaces[i]);
    }
    return mesh;
}

void place(Scene& scene, int mesh, const float* numbers)
{
    static SimpleObjectTemplate* const kind = new SimpleObjectTemplate();
    Object* object = new Object(kind);
    L::flags(object) |= ROOT | HAS_RESPONSE | INVERSE_STALE | RADIUS_STALE;
    // Written directly: the setter would file the object in the grid this program replaces.
    std::memcpy(object->m_absoluteTransformation.m, numbers, 64);
    L::collisionMesh(object) = new CollisionMesh(scene.meshes[mesh]);
    StaticPhysicsNode* node = new StaticPhysicsNode();
    node->setObject(object);
    L::physicsNode(object) = node;
    StaticResponsePhysics* response = new StaticResponsePhysics();
    response->setObject(object);
    L::responsePhysics(object) = response;
    scene.objects->placed.push_back(object);
}

void readScene(const std::string& path, Scene& scene)
{
    MaterialManager* materials = static_cast<MaterialManager*>(materialManager);
    HeightmapCluster* cluster = static_cast<HeightmapCluster*>(heightmapCluster);
    std::istringstream in(bytesOf(path));
    std::string line;
    while (std::getline(in, line))
    {
        std::istringstream words(line);
        std::string what;
        if (!(words >> what) || what == "#") continue;
        if (what == "field")
        {
            std::string raw, mat; int size; float step, rise;
            words >> raw >> mat >> size >> step >> rise;
            cluster->setClusterSize(1);
            cluster->setHeightmapSize(static_cast<int>((size - 1) * step));
            cluster->addHeightmap("Heightmap", 0, 0);
            Heightmap* map = static_cast<Heightmap*>(cluster->getPrimaryHeightmap());
            const Vec3 scale = {step, rise, step};
            map->setSize(size, size);
            map->setScale(scale);
            map->setBitResolution(16);
            map->setMaterialScale(1);
            map->loadMaterialData(mat);
            map->loadHeightData(raw);
        }
        else if (what == "water") { float y; words >> y; cluster->setSeaWaterLevel(y); }
        else if (what == "material")
        {
            int id, wire; float friction, elasticity, resistance;
            words >> id >> friction >> elasticity >> resistance >> wire;
            materials->setAttMaterial(id);
            Material* m = materials->getMaterialPtr(id);
            m->setFriction(friction); m->setElasticity(elasticity); m->setResistance(resistance);
            m->setIsBarbwire(wire != 0);
        }
        else if (what == "eye")
        {
            int pose; float y; words >> pose >> y;
            scene.kind->m_poseCameraPosition[pose].y = y;
        }
        else if (what == "mesh")
        {
            std::string file; words >> file;
            std::vector<int> surfaces; int s;
            while (words >> s) surfaces.push_back(s);
            scene.meshes.push_back(meshFrom(file, surfaces));
        }
        else if (what == "solid")
        {
            int mesh, ladder; float m[16];
            words >> mesh >> ladder;
            for (int i = 0; i < 16; ++i) words >> m[i];
            // The engine asks a ladder's own class for its climbing data, which a scene does not hold.
            if (!ladder) place(scene, mesh, m);
        }
        else if (what == "start") words >> scene.start.x >> scene.start.y >> scene.start.z >> scene.yaw;
        else if (what == "run")
        {
            Run r; words >> r.ticks >> r.forward >> r.strafe >> r.lookX >> r.lookY >> r.keys;
            scene.runs.push_back(r);
        }
        else { std::fprintf(stderr, "engine: unknown word %s\n", what.c_str()); std::exit(2); }
        if (words.fail() && !words.eof())
        {
            std::fprintf(stderr, "engine: cannot read: %s\n", line.c_str());
            std::exit(2);
        }
    }
}

Soldier* makeSoldier(const Scene& scene)
{
    Soldier* soldier = new Soldier(scene.kind);
    L::flags(soldier) |= ROOT | HAS_RESPONSE | RADIUS_STALE;

    CollisionMeshTemplate* capsule = new CollisionMeshTemplate();
    capsule->load(0, 0, false);
    L::collisionMesh(soldier) = new CollisionMesh(capsule);

    SoldierPhysicsNode* node = new SoldierPhysicsNode();
    node->setObject(soldier);
    node->setMass(200.0f);
    node->setDrag(1.0f);
    node->setGravityModifier(1.0f);
    L::physicsNode(soldier) = node;
    SoldierResponsePhysics* response = new SoldierResponsePhysics();
    response->setObject(soldier);
    L::responsePhysics(soldier) = response;

    ArmorGLComp* armor = new ArmorGLComp(new ArmorGLCompTemplate());
    armor->setObject(soldier);
    soldier->setComponent(IID_IArmorGLComp, armor);

    Mat4 at = Mat4::getIdentity();
    setRotateYDeg(at, scene.yaw);
    at.m[12] = scene.start.x; at.m[13] = scene.start.y; at.m[14] = scene.start.z;
    soldier->setAbsoluteTransformation(at);
    soldier->m_facingDegrees = scene.yaw;

    Camera* camera = new Camera(new CameraTemplate());
    (*soldier->getOwnCameras())[0] = camera;
    soldier->addChild(camera);
    Mat4 eye = Mat4::getIdentity();
    eye.m[13] = scene.kind->m_poseCameraPosition[0].y;
    camera->setRelativeTransformation(eye);

    soldier->m_sprintState.setConstants(scene.kind->getSprintDissipationTime(),
        scene.kind->getSprintRecoverTime(), scene.kind->getSprintLimit());
    soldier->m_sprintState.reset();
    node->setPrevTransformation(soldier->getAbsoluteTransformation());
    return soldier;
}

void press(io::PlayerInput& input, io::PlayerInputMap key, float value)
{
    input.inputs[key] = value;
    input.setInputIsMapped(key, true);
}

void replay(const Scene& scene, Soldier* soldier)
{
    SoldierPhysicsNode* node = static_cast<SoldierPhysicsNode*>(L::physicsNode(soldier));
    SoldierResponsePhysics* response = static_cast<SoldierResponsePhysics*>(L::responsePhysics(soldier));
    bool sprintHeld = false;
    int tick = 0;
    for (size_t i = 0; i < scene.runs.size(); ++i)
    {
        const Run& r = scene.runs[i];
        io::PlayerInput input;
        std::memset(&input, 0, sizeof input);
        press(input, io::PIThrottle, r.forward);
        press(input, io::PIYaw, r.strafe);
        press(input, io::PIMouseLookX, r.lookX);
        press(input, io::PIMouseLookY, r.lookY);
        press(input, io::PIAction, r.keys & 1 ? 1.0f : 0.0f);
        press(input, io::PICrouch, r.keys & 4 ? 1.0f : 0.0f);
        press(input, io::PILie, r.keys & 8 ? 1.0f : 0.0f);
        for (int t = 0; t < r.ticks; ++t)
        {
            // A player's sprint key: message 42 when it goes down, 41 while it stays down.
            const bool sprint = (r.keys & 2) && r.forward > 0.0f;
            if (sprint)
                soldier->handleMessage(static_cast<TemplateMessage>(sprintHeld ? 41 : 42), 0, false);
            sprintHeld = sprint;
            soldier->handlePlayerInput(0, input, TICK, 0);
            soldier->handleUpdate(TICK, 0);
            physicsNodeManager->update(TICK, 0, node);
            responsePhysicsManager->update(TICK, soldier);
            responsePhysicsManager->postFrameUpdate();
            node->setPrevTransformation(soldier->getAbsoluteTransformation());
            soldier->handleFrameUpdate(TICK);
            const Vec3& p = soldier->getAbsolutePosition();
            const Vec3& v = node->getPositionalSpeed();
            std::printf("%d %.9g %.9g %.9g %.9g %.9g %.9g %.9g %d %d\n", ++tick, p.x, p.y, p.z,
                        v.x, v.y, v.z, soldier->m_facingDegrees, soldier->m_pose, response->m_byteFA ? 1 : 0);
        }
    }
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) { std::fprintf(stderr, "usage: engine <scene>\n"); return 1; }
    g_system = new System();
    eventManager = new EventManager();
    classManager = new Classes();
    settings = new SettingsRepostitory();
    io::fileManager = new Files();
    collisionStatsData = new CollisionStatsData();
    responsePhysicsManager = new ResponsePhysicsManager();
    materialManager = new MaterialManager();
    objectTemplateManager = new ObjectTemplateManager();
    Objects* objects = new Objects();
    objectManager = objects;
    physicsNodeManager = new PhysicsNodeManager();
    basicPhysicsSystem = new BasicPhysicsSystem();
    playerManager = new PlayerManager();
    heightmapCluster = new HeightmapCluster();
    gameLogic = new Rules();
    g_bfSound = new BfSoundNull();
    // The meshes that draw a collision mesh need the renderer.
    *Vars::getInt("coll-forceOff-debugmeshes", 0) = 1;
    *Vars::getInt("anim_playSoldierAnimations", 1) = 0;
    *Vars::getInt("anim_playSoldierPostAnimations", 1) = 0;

    Scene scene;
    scene.kind = new SoldierKind();
    scene.objects = objects;
    readScene(argv[1], scene);
    replay(scene, makeSoldier(scene));
    std::fflush(stdout);
    std::_Exit(0);
}
