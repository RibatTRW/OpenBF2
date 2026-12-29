// Runs the client's own Soldier::updateThirdPersonAnimations on a skeleton.
#include "Animation/BoneAnimation/Skeleton.h"
#include "Game/Objects/Game/Soldier.h"
#include "Game/Objects/ICameraObject.h"
#include <cmath>
#include <cstdint>
#include <cstring>
using namespace dice;
using namespace dice::hfe;

// The soldier and his camera are zeroed memory with a table of virtual functions that holds only the
// two that the engine calls on them. Any other call jumps to address 0.
alignas(16) static unsigned char soldierMemory[sizeof(world::Soldier)], cameraMemory[64];
static void* table[512];
static Mat4 body, eye;
static const Mat4& transformation(void* self) { return self == static_cast<void*>(cameraMemory) ? eye : body; }
static void* itself(void* self, unsigned) { return self; }

template<class Method> static void serve(void* object, Method method, void* function)
{
    std::intptr_t raw[2];   // Itanium ABI: one more than the place in the table, and the part of the object.
    static_assert(sizeof method == sizeof raw, "");
    std::memcpy(raw, &method, sizeof raw);
    *reinterpret_cast<void***>(static_cast<unsigned char*>(object) + raw[1]) = table;
    table[(raw[0] - 1) / sizeof(void*)] = function;
}

world::ICameraObject* world::Soldier::getSoldierCamera() { return reinterpret_cast<ICameraObject*>(cameraMemory); }

// The view's upward part from which the engine's formula gives exactly this pitch.
static bool upward(float pitch, float& out)
{
    const float start = std::sin(pitch / -57.295776f);
    for (int way = -1; way <= 1; way += 2)
    {
        out = start;
        for (int i = 0; i < 4096; ++i, out = std::nextafter(out, 2.0f * way))
            if (std::fabs(out) <= 1.0f && asinf(out) * -57.295776f == pitch)
                return true;
    }
    return false;
}

bool followAim(anim::Skeleton* skeleton, float pitch, int stance)
{
    float up;
    if (!upward(pitch, up))
        return false;
    world::Soldier* soldier = reinterpret_cast<world::Soldier*>(soldierMemory);
    serve(soldier, &world::Soldier::getAbsoluteTransformation, reinterpret_cast<void*>(transformation));
    serve(cameraMemory, &world::IObject::getAbsoluteTransformation, reinterpret_cast<void*>(transformation));
    serve(cameraMemory, &world::ICameraObject::queryInterface, reinterpret_cast<void*>(itself));
    body = eye = Mat4::getIdentity();
    eye.m[9] = up;
    eye.m[10] = std::sqrt(1.0f - up * up);
    soldier->m_characterMode = 1;
    soldier->m_collisionSkeleton = skeleton;
    soldier->m_pose = stance;
    soldier->updateThirdPersonAnimations(0.0f, false);
    return true;
}
