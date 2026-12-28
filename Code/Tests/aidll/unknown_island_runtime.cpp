// [TEMP] Navigation query for an area that has no island (docs/retail-fixes.md, "Bots attack a flag
// that stands off their map"). It links the whole production AI library, so nothing is stood in.
// The flag, the queried point and the island are those of a server that crashed on
// cpname_gaza_2_coop16_bombedalley; the ground is one square, since game files are not in this tree.
#include "../../BF2/AI/AIDLL/AI/Main/AIPathfinding.h"
#include "../../BF2/AI/AIDLL/AI/AIPathFinding/Material/MaterialManager.h"
#include "../../BF2/AI/AIDLL/AI/AIPathFinding/NavMesh/QuadTree.h"
#include "../../BF2/AI/AIDLL/AI/AIPathFinding/NavMesh/QuadTreeManager.h"
#include "../../BF2/IO/File/File.h"
#include "../../BF2/IO/Stream/MemStream.h"
#include <cstdio>
#include <cstdlib>

using namespace dice::hfe;
using namespace dice::hfe::ai;

// An explicit instantiation may name a private member, which is the only way to give io::File a
// stream without the engine's file manager.
template<class Tag, typename Tag::type Member>
struct PrivateMember { friend typename Tag::type access(Tag) { return Member; } };
struct FileStream { using type = io::INonlinearStream* io::File::*; friend type access(FileStream); };
template struct PrivateMember<FileStream, &io::File::m_file>;

static void require(bool condition, const char* what)
{
    if (condition)
        return;
    std::fprintf(stderr, "FAIL %s\n", what);
    std::exit(1);
}

// One walkable square of `half` metres to each side of `centre`, in the .qtr layout that
// QuadTree::readFromFile reads.
static QuadTree* squareOfGround(const Vec3& centre, float half)
{
    const float left = centre.x - half, right = centre.x + half;
    const float front = centre.z - half, back = centre.z + half;
    io::MemStream* const stream = new io::MemStream;
    stream->setSize(256); // a stream that grows while it is written loses what it held
    stream->clear();
    io::File file;
    file.*access(FileStream{}) = stream;

    file.write(3); // file version
    for (float bound : {left, front, right, back, 2.0f * half})
        file.write(bound);

    file.write(1u); // nodes: one leaf that holds one polygon
    for (int child = 0; child < 4; ++child)
        file.write(0u);
    file.write(static_cast<unsigned char>(1));
    file.write(static_cast<unsigned char>(1));
    file.write(static_cast<unsigned short>(0));
    file.write(0u);

    file.write(1u); // polygons: four corners, material 1, no cluster, first index 0, facing up
    file.write(static_cast<unsigned char>(4));
    file.write(static_cast<unsigned char>(1));
    file.write(static_cast<unsigned short>(0));
    file.write(0u);
    for (float axis : {0.0f, 1.0f, 0.0f})
        file.write(axis);

    file.write(1u); // the leaf's polygon list
    file.write(0u);

    file.write(4u); // corners
    const float corners[4][2] = {{left, front}, {left, back}, {right, back}, {right, front}};
    for (const float* corner : corners)
        for (float axis : {corner[0], centre.y, corner[1]})
            file.write(axis);

    file.write(4u);
    for (unsigned int index = 0; index < 4; ++index)
        file.write(index);
    file.write(4u); // no neighbour on any edge
    for (int edge = 0; edge < 4; ++edge)
        file.write(0xFFFFFFFFu);

    file.seek(io::SEEKORIGIN_BEGIN, 0);
    QuadTree* const ground = new QuadTree(0);
    ground->readFromFile(file);
    return ground;
}

int main()
{
    const Vec3 flag = {60.7540016f, 24.0f, -239.716995f};
    const Vec3 besideFlag = {44.1199608f, 25.3251724f, -234.307312f};
    const Vec3 offTheGround = {102.0187f, 26.271637f, -135.580154f};
    const unsigned int noIsland = 0xFFFFFFFFu;

    // Kept to the end of the process: freeing a tree calls the engine's drawing interface.
    AIPathfinding::MapContainer& map = *new AIPathfinding::MapContainer("infantry", 0);
    map.m_quadTreeManager->m_quadTrees.push_back(
        std::make_pair(squareOfGround(flag, 50.0f), static_cast<ClusterGraph*>(nullptr)));
    MaterialManager materials;

    require(map.isValidPosition(besideFlag, &materials, 0u, true),
            "the point beside the flag is on island 0");
    require(map.isValidPosition(besideFlag, &materials, noIsland, true),
            "without an island, a point on the ground is valid");
    require(!map.isValidPosition(offTheGround, &materials, noIsland, true),
            "without an island, a point off the ground is not valid");
    std::puts("unknown_island_runtime: 3 checks passed");
    return 0;
}
