// Byte layout of the local bridge. The Blood half is blood/pkg/bridge/wire.blood; README.md in this
// folder is the written contract both follow.

#ifndef BLOODBRIDGE_WIRE_H
#define BLOODBRIDGE_WIRE_H

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace bloodbridge {

const std::uint8_t kVersion = 2;

enum MessageType : std::uint8_t
{
    kState = 1,
    kNames = 2,
    kFlags = 3,
    kSpawnPoints = 4,
    kKits = 5,
    kEvent = 6,
    kOwnTeam = 7,
    kImpact = 8,
    kInput = 16,
};

enum EntityKind : std::uint8_t { kSoldier = 0, kVehicle = 1, kProjectile = 2 };

enum EntityFlag : std::uint16_t
{
    kFiring = 1 << 0,
    kCrouching = 1 << 1,
    kProne = 1 << 2,
    kReloading = 1 << 3,
    kSprinting = 1 << 4,
    kInAir = 1 << 5,
};

enum EventKind : std::uint8_t { kHit = 1, kKill = 2, kRoundEnd = 3 };

enum ImpactKind : std::uint8_t { kLanded = 0, kBlewUp = 1 };

enum OwnPart : std::uint8_t { kDidIt = 1 << 0, kDied = 1 << 1 };

enum Button : std::uint32_t
{
    kButtonFire = 1 << 0,
    kButtonAltFire = 1 << 1,
    kButtonJump = 1 << 2,
    kButtonCrouch = 1 << 3,
    kButtonProne = 1 << 4,
    kButtonSprint = 1 << 5,
    kButtonReload = 1 << 6,
    kButtonUse = 1 << 7,
    kButtonDrop = 1 << 8,
    kButtonGiveUp = 1 << 9,
    kButtonSwitchTeam = 1 << 10,
    kButtonSendTables = 1 << 11,
    kButtonSendEvents = 1 << 12,
    kButtonSendImpacts = 1 << 13,
};

const std::uint16_t kNoId = 0xFFFF;
const std::uint8_t kNoKit = 0xFF;
const std::size_t kInputSize = 30;

// What a soldier wears and holds, and how far his upper body bends to follow the view.
struct SoldierPart
{
    std::uint16_t kit;
    // The number of the kit's own part in its mesh file, which holds every kit of a side.
    std::uint8_t kitNumber;
    std::uint16_t weapon;
    // Degrees, positive looks down.
    float aim;
    // 0 is not aiming; 1 and up are the weapon's steps of aiming.
    std::uint8_t zoom;
};

struct Entity
{
    std::uint16_t id;
    EntityKind kind;
    std::uint8_t team;
    std::uint16_t flags;
    std::uint16_t name;
    float position[3];
    float rotation[3];
    float health;
    // Only a soldier's is sent.
    SoldierPart soldier;
};

struct Input
{
    std::uint32_t sequence;
    std::uint32_t buttons;
    float forward;
    float sideways;
    float yaw;
    float pitch;
    std::uint8_t weaponSlot;
    std::uint8_t kit;
    std::uint16_t spawnPoint;
};

// Explicit byte shifts, so the message is little-endian whatever the host is.
class Writer
{
public:
    explicit Writer(MessageType type) { u8(kVersion); u8(type); }

    void u8(std::uint8_t v) { m_bytes.push_back(v); }
    void u16(std::uint16_t v) { u8(static_cast<std::uint8_t>(v)); u8(static_cast<std::uint8_t>(v >> 8)); }
    void u32(std::uint32_t v) { u16(static_cast<std::uint16_t>(v)); u16(static_cast<std::uint16_t>(v >> 16)); }
    void f32(float v)
    {
        std::uint32_t bits;
        std::memcpy(&bits, &v, sizeof bits);
        u32(bits);
    }
    void text(const std::string& s)
    {
        const std::size_t n = s.size() < 255 ? s.size() : 255;
        u8(static_cast<std::uint8_t>(n));
        m_bytes.insert(m_bytes.end(), s.begin(), s.begin() + static_cast<std::ptrdiff_t>(n));
    }
    // Fills in a count that is known only after its items are written.
    std::size_t reserveU16() { const std::size_t at = m_bytes.size(); u16(0); return at; }
    void setU16(std::size_t at, std::uint16_t v)
    {
        m_bytes[at] = static_cast<std::uint8_t>(v);
        m_bytes[at + 1] = static_cast<std::uint8_t>(v >> 8);
    }

    const std::vector<std::uint8_t>& bytes() const { return m_bytes; }

private:
    std::vector<std::uint8_t> m_bytes;
};

inline void writeEntity(Writer& w, const Entity& e)
{
    w.u16(e.id);
    w.u8(e.kind);
    w.u8(e.team);
    w.u16(e.flags);
    w.u16(e.name);
    for (float v : e.position)
        w.f32(v);
    for (float v : e.rotation)
        w.f32(v);
    w.f32(e.health);
    if (e.kind != kSoldier)
        return;
    w.u16(e.soldier.kit);
    w.u8(e.soldier.kitNumber);
    w.u16(e.soldier.weapon);
    w.f32(e.soldier.aim);
    w.u8(e.soldier.zoom);
}

inline std::uint32_t readU32(const std::uint8_t* p)
{
    return static_cast<std::uint32_t>(p[0]) | static_cast<std::uint32_t>(p[1]) << 8 |
           static_cast<std::uint32_t>(p[2]) << 16 | static_cast<std::uint32_t>(p[3]) << 24;
}

inline float readF32(const std::uint8_t* p)
{
    const std::uint32_t bits = readU32(p);
    float v;
    std::memcpy(&v, &bits, sizeof v);
    return v;
}

/// Reads one client message. Returns false, leaving `out` alone, for any other version, type or
/// length, and for a number that is not finite: one NaN would spread through the physics step.
inline bool readInput(const std::uint8_t* p, std::size_t size, Input& out)
{
    if (size != kInputSize || p[0] != kVersion || p[1] != kInput)
        return false;
    Input in;
    in.sequence = readU32(p + 2);
    in.buttons = readU32(p + 6);
    in.forward = readF32(p + 10);
    in.sideways = readF32(p + 14);
    in.yaw = readF32(p + 18);
    in.pitch = readF32(p + 22);
    in.weaponSlot = p[26];
    in.kit = p[27];
    in.spawnPoint = static_cast<std::uint16_t>(p[28] | p[29] << 8);
    if (!std::isfinite(in.forward) || !std::isfinite(in.sideways) || !std::isfinite(in.yaw) ||
        !std::isfinite(in.pitch))
        return false;
    out = in;
    return true;
}

} // namespace bloodbridge

#endif // BLOODBRIDGE_WIRE_H
