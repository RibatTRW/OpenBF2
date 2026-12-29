// Walks the C++ engine's own Soldier through a recorded scene and prints one line per tick, in the
// form `walk replay` prints. The scene format is documented in ../scene.blood.
//
// Real engine code: Soldier, SoldierPhysicsNode, SoldierResponsePhysics, ResponsePhysicsManager,
// CollisionMeshTemplate, HeightmapCluster, Heightmap, MaterialManager, BasicPhysicsSystem, Camera,
// ObjectManager with its BinTreeCuller and QuadTreeCuller, PhysicsNodeManager, and where a scene has a ladder
// Ladder, LadderContainer and Player.
// Stand-ins, all below: the rules of the game are a client's that never answers, the soldier has no sound or
// animation, and a held item does nothing. The parts of the engine left out altogether are null
// pointers in absent.cpp.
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
#include "Game/GameLogic/Player.h"
#include "Game/GameServer/ServerSettings.h"
#include "Game/IGame.h"
#include "Game/Objects/Base/Camera.h"
#include "Game/Objects/Base/SimpleObjectTemplate.h"
#include "Game/Objects/CameraTemplate.h"
#include "Game/Objects/Game/Ladder.h"
#include "Game/Objects/Game/LadderContainer.h"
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
#include "IO/Network/NetworkableBase.h"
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
#include "Physics/PhysicsUtil.h"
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

// A player is made as on a server: on a client it reads the voice lines the person has heard from disk.
static bool makingPlayer = false;
bool isDedicated() { return makingPlayer; }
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
const unsigned int ROOT = 0x01000000u, HAS_RESPONSE = 0x100u, IN_GRID = 0x400u, MOVES = 8u,
    INVERSE_STALE = 0x10000000u, RADIUS_STALE = 0x20000000u, VISUAL_RADIUS_STALE = 0x00040000u;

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
    Vec3 camera;
    // The engine asks its renderer. The camera only decides which remote soldiers are near enough to collide.
    void getCameraInfo(Mat4* transform, float* farPlane, float* viewDistance) override
    {
        if (transform)
        {
            *transform = Mat4::getIdentity();
            transform->m[12] = camera.x; transform->m[13] = camera.y; transform->m[14] = camera.z;
        }
        if (farPlane) *farPlane = 1000.0f;
        if (viewDistance) *viewDistance = 1000.0f;
    }
};

class Rules : public GameLogic
{
public:
    Rules() { m_isServer = false; m_gameStatus = 1; m_isLevelLoaded = true; }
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

// Where the network puts somebody else's soldier in one tick.
struct Track { Vec3 at, speed; };

struct Walker
{
    Vec3 start;
    float yaw;
    bool armed;
    std::vector<Run> runs;
    std::vector<Track> track;

    Player* player;
    Soldier* soldier;
    SoldierPhysicsNode* node;
    SoldierResponsePhysics* response;
    size_t run;
    int ran;
    bool sprintHeld;
};

struct Scene
{
    std::vector<Walker> walkers;    // the player's own soldier first
    std::vector<CollisionMeshTemplate*> meshes;
    bool ladders;                   // then the player's own soldier has a player, whom a ladder seats
    SoldierKind* kind;
    Objects* objects;
};

// A soldier that only repeats what the network said, as every other player's is on a client.
class Ghost : public io::NetworkableBase
{
public:
    Ghost() { m_ghostActive = true; m_isInNetwork = false; }
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 1; }
    void* queryInterface(unsigned int) const override { return 0; }
    bool init(void*) override { return true; }
    void updateStateMask(unsigned int*) override {}
    bool getNetUpdate(io::BitStream&, io::BaseLineData*, unsigned int, int) override { unexpected("a net update"); }
    void setNetUpdate(io::BitStream&, float, bool, io::BaseLineData*, int) override { unexpected("a net update"); }
};

class Silence : public BfSoundNull
{
    ISoundEngine* engine() const override;
};

// The engine calls some interfaces without asking whether they are there. This object answers nought to all.
void* nothing() { return 0; }
void* idle()
{
    static void* calls[256];
    static void** object = calls;
    for (int i = 0; i < 256; ++i) calls[i] = reinterpret_cast<void*>(&nothing);
    return &object;
}

ISoundEngine* Silence::engine() const { return static_cast<ISoundEngine*>(idle()); }

// A soldier falls freely only with an item in the hands; the item is put away and taken out again.
class Item : public Object
{
public:
    explicit Item(ObjectTemplate* kind) : Object(kind) {}
    void* queryInterface(unsigned int iid) const override
    {
        const bool weapon = iid == IID_IItemObject || iid == IID_IWeaponObject;
        return weapon ? idle() : Object::queryInterface(iid);
    }
};

// The seat a climber gets, with Project Reality's numbers: the soldier sits a metre above the seat's own
// place, and the seat's camera turns with the mouse.
class LadderSeat : public LadderContainerTemplate
{
public:
    LadderSeat()
    {
        setName("LadderContainer");
        setId(1);
        CameraTemplate* camera = new CameraTemplate();
        camera->setName("LadderCamera");
        camera->setId(2);
        const Vec3 low = {-130.0f, -60.0f, 0.0f}, high = {130.0f, 60.0f, 0.0f}, speed = {90.0f, 90.0f, 0.0f};
        const Vec3 gain = {5000.0f, 5000.0f, 0.0f};
        camera->m_minRotation = low; camera->m_maxRotation = high;
        camera->m_maxSpeed = speed; camera->m_acceleration = gain;
        camera->m_inputToYaw = io::PIMouseLookX; camera->m_inputToPitch = io::PIMouseLookY;
        ObjectTemplateManager* known = static_cast<ObjectTemplateManager*>(objectTemplateManager);
        known->m_objTemplateNameHashes.insert("LadderContainer", this);
        known->m_objTemplateNameHashes.insert("LadderCamera", camera);
        known->m_objTemplateTree[1] = this;
        known->m_objTemplateTree[2] = camera;
        TemplateInfo* eye = new TemplateInfo("LadderCamera");
        eye->m_transformation = Mat4::getIdentity();
        eye->m_transformation.m[13] = 1.5f; eye->m_transformation.m[14] = -0.4f;
        m_templateInfos.push_back(eye);
        m_maintainCameraOnExit = true;
        m_seatParent.seatInformation = "LadderContainer";
        m_seatParent.seatTransformation = Mat4::getIdentity();
        m_seatParent.seatTransformation.m[13] = 1.0f;
    }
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

void place(Scene& scene, int mesh, bool ladder, const float* numbers)
{
    static SimpleObjectTemplate* const kind = new SimpleObjectTemplate();
    static LadderTemplate* const ladderKind = new LadderTemplate();
    Object* object = ladder ? new Ladder(ladderKind) : new Object(kind);
    scene.ladders = scene.ladders || ladder;
    L::flags(object) |= ROOT | HAS_RESPONSE | IN_GRID | INVERSE_STALE | RADIUS_STALE | VISUAL_RADIUS_STALE;
    std::memcpy(object->m_absoluteTransformation.m, numbers, 64);
    L::collisionMesh(object) = new CollisionMesh(scene.meshes[mesh]);
    StaticPhysicsNode* node = new StaticPhysicsNode();
    node->setObject(object);
    L::physicsNode(object) = node;
    StaticResponsePhysics* response = new StaticResponsePhysics();
    response->setObject(object);
    L::responsePhysics(object) = response;
    scene.objects->addObjectToGrid(object);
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
            std::string raw, mat; int size, bits, sectorX, sectorZ; float step, rise;
            words >> raw >> mat >> size >> step >> rise >> bits >> sectorX >> sectorZ;
            cluster->addHeightmap("Heightmap", sectorX, sectorZ);
            Heightmap* map = static_cast<Heightmap*>(cluster->m_activeHeightmap);
            const Vec3 scale = {step, rise, step};
            map->setSize(size, size);
            map->setScale(scale);
            map->setBitResolution(bits);
            map->setMaterialScale(1);
            if (mat != "-") map->loadMaterialData(mat);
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
            place(scene, mesh, ladder != 0, m);
        }
        else if (what == "start" || what == "other")
        {
            Walker w = Walker();
            words >> w.start.x >> w.start.y >> w.start.z >> w.yaw;
            scene.walkers.push_back(w);
        }
        else if (what == "armed") scene.walkers.back().armed = true;
        else if (what == "run")
        {
            Run r; words >> r.ticks >> r.forward >> r.strafe >> r.lookX >> r.lookY >> r.keys;
            scene.walkers.back().runs.push_back(r);
        }
        else if (what == "track")
        {
            Track t; words >> t.at.x >> t.at.y >> t.at.z >> t.speed.x >> t.speed.y >> t.speed.z;
            scene.walkers.back().track.push_back(t);
        }
        else { std::fprintf(stderr, "engine: unknown word %s\n", what.c_str()); std::exit(2); }
        if (words.fail() && !words.eof())
        {
            std::fprintf(stderr, "engine: cannot read: %s\n", line.c_str());
            std::exit(2);
        }
    }
}

void makeSoldier(const Scene& scene, Walker& walker, bool own)
{
    Soldier* soldier = new Soldier(scene.kind);
    L::flags(soldier) |= ROOT | HAS_RESPONSE | IN_GRID | MOVES | RADIUS_STALE | VISUAL_RADIUS_STALE;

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
    setRotateYDeg(at, walker.yaw);
    at.m[12] = walker.start.x; at.m[13] = walker.start.y; at.m[14] = walker.start.z;
    soldier->setAbsoluteTransformation(at);
    soldier->m_facingDegrees = walker.yaw;

    Camera* camera = new Camera(new CameraTemplate());
    (*soldier->getOwnCameras())[0] = camera;
    soldier->addChild(camera);
    Mat4 eye = Mat4::getIdentity();
    eye.m[13] = scene.kind->m_poseCameraPosition[0].y;
    camera->setRelativeTransformation(eye);

    soldier->m_sprintState.setConstants(scene.kind->getSprintDissipationTime(),
        scene.kind->getSprintRecoverTime(), scene.kind->getSprintLimit());
    soldier->m_sprintState.reset();
    if (walker.armed)
    {
        if (soldier->m_itemObjects.size() < 2) soldier->m_itemObjects.resize(2);
        soldier->m_itemObjects[1] = new Item(new SimpleObjectTemplate());
        soldier->m_activeItemIndex = 1;
    }
    if (!walker.track.empty()) soldier->m_networkable = new Ghost();
    node->setHasSeparatePhysicsUpdate(own);
    if (!own) physicsNodeManager->addPhysicsNode(node);
    // Last, as SoldierNetworkable does: joining the list forgets the previous place.
    node->setPrevTransformation(soldier->getAbsoluteTransformation());
    responsePhysicsManager->addObject(soldier);
    scene.objects->addObjectToGrid(soldier);
    if (own && scene.ladders)
    {
        makingPlayer = true;
        Player* player = new Player(0, 0);
        makingPlayer = false;
        player->m_freeCameraEnabled = false;
        static_cast<PlayerManager*>(playerManager)->m_localHumanPlayer = player;
        player->setDefaultVehicle(soldier);
        player->_setVehicle(soldier, 0);
        soldier->enter(player);
        // The mouse turns a soldier in proportion to the player's field of view.
        player->m_fov = player->getCamera()->getActiveFOV();
        walker.player = player;
    }
    walker.soldier = soldier; walker.node = node; walker.response = response;
}

void press(io::PlayerInput& input, io::PlayerInputMap key, float value)
{
    input.inputs[key] = value;
    input.setInputIsMapped(key, true);
}

// The keys of the walker's next tick; without any left it stands still.
void steer(Walker& walker)
{
    Run r = Run();
    if (walker.run < walker.runs.size())
    {
        r = walker.runs[walker.run];
        if (++walker.ran == r.ticks) { ++walker.run; walker.ran = 0; }
    }
    io::PlayerInput input;
    std::memset(&input, 0, sizeof input);
    press(input, io::PIThrottle, r.forward);
    press(input, io::PIYaw, r.strafe);
    press(input, io::PIMouseLookX, r.lookX);
    press(input, io::PIMouseLookY, r.lookY);
    press(input, io::PIAction, r.keys & 1 ? 1.0f : 0.0f);
    press(input, io::PICrouch, r.keys & 4 ? 1.0f : 0.0f);
    press(input, io::PILie, r.keys & 8 ? 1.0f : 0.0f);
    press(input, io::PISprint, r.keys & 2 ? 1.0f : 0.0f);
    // A player's sprint key: message 42 when it goes down, 41 while it stays down.
    const bool sprint = (r.keys & 2) && r.forward > 0.0f;
    if (sprint)
        walker.soldier->handleMessage(static_cast<TemplateMessage>(walker.sprintHeld ? 41 : 42), 0, false);
    walker.sprintHeld = sprint;
    if (walker.player) walker.player->handleInput(input, TICK, 0);
    else walker.soldier->handlePlayerInput(0, input, TICK, 0);
}

void print(const Walker& walker)
{
    const Vec3& p = walker.soldier->getAbsolutePosition();
    const Vec3& v = walker.node->getPositionalSpeed();
    std::printf(" %.9g %.9g %.9g %.9g %.9g %.9g %.9g %d %d", p.x, p.y, p.z, v.x, v.y, v.z,
                walker.soldier->m_facingDegrees, walker.soldier->m_pose, walker.response->m_byteFA ? 1 : 0);
}

// One tick in the order of a client's: everybody's input and update, movement, the network's word on the
// others, the collisions of the others, and last the player's own.
void replay(Scene& scene)
{
    std::vector<Walker>& all = scene.walkers;
    int ticks = 0;
    for (size_t i = 0; i < all[0].runs.size(); ++i) ticks += all[0].runs[i].ticks;
    for (int tick = 1; tick <= ticks; ++tick)
    {
        scene.objects->camera = all[0].soldier->getAbsolutePosition();
        for (size_t i = 1; i < all.size(); ++i)
            if (all[i].track.empty()) steer(all[i]);
        steer(all[0]);
        Player* player = all[0].player;
        if (player) performHandleUpdate(TICK, player->getVehicle(), 0, false);
        for (size_t i = player ? 1 : 0; i < all.size(); ++i) all[i].soldier->handleUpdate(TICK, 0);
        if (player) performMobilePhysicsUpdate(TICK, player->getVehicle(), false);
        else physicsNodeManager->update(TICK, 0, all[0].node);
        if (all.size() > 1) physicsNodeManager->update(TICK, 0, 0);
        for (size_t i = 1; i < all.size(); ++i)
            if (!all[i].track.empty())
            {
                const Track& t = all[i].track[tick <= static_cast<int>(all[i].track.size()) ? tick - 1 : all[i].track.size() - 1];
                all[i].node->setAbsolutePosition(t.at);
                all[i].node->setPositionalSpeed(t.speed);
            }
        objectManager->updateObjectsInGrid();
        responsePhysicsManager->reset();
        responsePhysicsManager->update(TICK, 0);
        objectManager->updateObjectsInGrid();
        responsePhysicsManager->reset();
        if (player) performMobileCollisionUpdate(TICK, player->getVehicle(), false);
        else responsePhysicsManager->update(TICK, all[0].soldier);
        responsePhysicsManager->postFrameUpdate();
        for (size_t i = 0; i < all.size(); ++i) all[i].soldier->handleFrameUpdate(TICK);
        std::printf("%d", tick);
        for (size_t i = 0; i < all.size(); ++i) print(all[i]);
        std::printf("\n");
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
    HeightmapCluster* cluster = new HeightmapCluster();
    cluster->setClusterSize(3);
    cluster->setHeightmapSize(1024);
    heightmapCluster = cluster;
    gameLogic = new Rules();
    game = static_cast<IGame*>(idle());
    g_bfSound = new Silence();
    // The meshes that draw a collision mesh need the renderer.
    *Vars::getInt("coll-forceOff-debugmeshes", 0) = 1;
    *Vars::getInt("anim_playSoldierAnimations", 1) = 0;
    *Vars::getInt("anim_playSoldierPostAnimations", 1) = 0;

    Scene scene;
    scene.kind = new SoldierKind();
    scene.ladders = false;
    new LadderSeat();
    scene.objects = objects;
    const Vec2 low = {-512.0f, -512.0f}, high = {512.0f, 512.0f};
    objects->initGrid(low, high, 0, Vec3());
    readScene(argv[1], scene);
    for (size_t i = 0; i < scene.walkers.size(); ++i) makeSoldier(scene, scene.walkers[i], i == 0);
    replay(scene);
    std::fflush(stdout);
    std::_Exit(0);
}
