// Byte layout of a client recording. README.md in this folder is the written contract.

#ifndef CLIENTRECORD_FORMAT_H
#define CLIENTRECORD_FORMAT_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace clientrecord {

const char kMagic[8] = { 'B', 'F', '2', 'C', 'L', 'I', 'E', 'N' };
const std::uint16_t kVersion = 1;
const std::uint32_t kNobody = 0xFFFFFFFF;
const std::uint16_t kNone = 0xFFFF;

/// The groups of one tick, in the order they are written.
enum Group : std::uint8_t
{
    kNames = 0,
    kReceived,
    kActions,
    kSent,
    kObjects,
    kOwn,
    kWeapons,
    kPlayers,
    kSquads,
    kRound,
    kEffects,
    kSounds,
    kDisplay,
    kFrames,
    kGroups
};

enum Kind : std::uint8_t { kSoldier = 0, kVehicle, kPart, kProjectile, kOther };

enum PlayerFlag : std::uint16_t
{
    kBot = 1 << 0,
    kAlive = 1 << 1,
    kManDown = 1 << 2,
    kCommander = 1 << 3,
    kSquadLeader = 1 << 4,
    kConnected = 1 << 5,
    kLocal = 1 << 6,
};

enum WeaponFlag : std::uint8_t { kWeaponFiring = 1 << 0, kWeaponReloading = 1 << 1 };

enum DisplayType : std::uint8_t { kBool = 0, kInt, kFloat, kText, kWideText };

// Explicit byte shifts, so a file is little-endian whatever the host is. A float is its bits: a
// comparison of two clients must see the smallest difference.
class Bytes
{
public:
    void u8(std::uint32_t v) { m_bytes.push_back(static_cast<std::uint8_t>(v)); }
    void u16(std::uint32_t v) { u8(v); u8(v >> 8); }
    void u32(std::uint32_t v) { u16(v); u16(v >> 16); }
    void f32(float v)
    {
        std::uint32_t bits;
        std::memcpy(&bits, &v, sizeof bits);
        u32(bits);
    }
    void f32(const float* v, int count)
    {
        for (int i = 0; i < count; ++i)
            f32(v[i]);
    }
    /// A u16 length and the bytes; what does not fit in the length is cut.
    void block(const void* bytes, std::size_t size)
    {
        const std::size_t n = size < 0xFFFF ? size : 0xFFFF;
        u16(static_cast<std::uint32_t>(n));
        const std::uint8_t* const from = static_cast<const std::uint8_t*>(bytes);
        m_bytes.insert(m_bytes.end(), from, from + n);
    }
    void text(const std::string& s) { block(s.data(), s.size()); }
    void append(const Bytes& other) { m_bytes.insert(m_bytes.end(), other.m_bytes.begin(), other.m_bytes.end()); }
    const std::vector<std::uint8_t>& bytes() const { return m_bytes; }
    std::size_t size() const { return m_bytes.size(); }

private:
    std::vector<std::uint8_t> m_bytes;
};

/// CRC-32 as zlib and Python's zlib.crc32 count it.
inline std::uint32_t checksum(const std::vector<std::uint8_t>& bytes)
{
    std::uint32_t sum = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < bytes.size(); ++i)
    {
        sum ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit)
            sum = sum >> 1 ^ (sum & 1 ? 0xEDB88320u : 0);
    }
    return ~sum;
}

inline Bytes header()
{
    Bytes b;
    for (std::size_t i = 0; i < sizeof kMagic; ++i)
        b.u8(static_cast<std::uint8_t>(kMagic[i]));
    b.u16(kVersion);
    return b;
}

/// One tick as it stands in the file: its length, its number and steps with their checksum, then every
/// group with its own number, length and checksum.
inline Bytes tickBytes(std::uint32_t number, std::uint32_t steps, const Bytes (&groups)[kGroups])
{
    Bytes tick;
    tick.u32(number);
    tick.u8(steps);
    tick.u32(checksum(tick.bytes()));
    for (std::uint32_t g = 0; g < kGroups; ++g)
    {
        tick.u8(g);
        tick.u32(static_cast<std::uint32_t>(groups[g].size()));
        tick.append(groups[g]);
        tick.u32(checksum(groups[g].bytes()));
    }
    Bytes out;
    out.u32(static_cast<std::uint32_t>(tick.size()));
    out.append(tick);
    return out;
}

/// Follows the last tick. A file without it was cut, or its client did not end by itself.
inline Bytes endMark()
{
    Bytes out;
    out.u32(0);
    return out;
}

// One row of each group. Object ids are the client's own; a row holds kNobody where there is no object.

struct ObjectRow
{
    Kind kind;
    std::uint16_t network, name;
    std::uint32_t parent, flags;
    float place[12], speed[3], turning[3], hitPoints;
    std::uint8_t state;     // a soldier's pose, the team of a vehicle or a part

    Bytes bytes() const
    {
        Bytes out;
        out.u8(kind);
        out.u16(network);
        out.u16(name);
        out.u32(parent);
        out.u32(flags);
        out.f32(place, 12);
        out.f32(speed, 3);
        out.f32(turning, 3);
        out.f32(hitPoints);
        out.u8(state);
        return out;
    }
};

struct OwnRow
{
    std::uint32_t player, soldier, vehicle, seat, weapons[3], item;
    float stamina;
    bool firstPerson;
    float openingAngle;

    Bytes bytes() const
    {
        Bytes out;
        out.u32(player);
        out.u32(soldier);
        out.u32(vehicle);
        out.u32(seat);
        for (int slot = 0; slot < 3; ++slot)
            out.u32(weapons[slot]);
        out.u32(item);
        out.f32(stamina);
        out.u8(firstPerson ? 1 : 0);
        out.f32(openingAngle);
        return out;
    }
};

struct WeaponRow
{
    std::uint16_t network, name;
    std::uint32_t parent, rounds, magazines;
    std::uint8_t flags;
    std::uint32_t fireAtTick;
    float heat, deviation;
    std::uint32_t zoom;

    Bytes bytes() const
    {
        Bytes out;
        out.u16(network);
        out.u16(name);
        out.u32(parent);
        out.u32(rounds);
        out.u32(magazines);
        out.u8(flags);
        out.u32(fireAtTick);
        out.f32(heat);
        out.f32(deviation);
        out.u32(zoom);
        return out;
    }
};

struct PlayerRow
{
    std::uint16_t name;
    std::uint8_t team, squad;
    std::uint16_t flags;
    std::uint32_t kit, spawnGroup, spawnAtTick, ping, soldier, vehicle, score, counts[6], rank;

    Bytes bytes() const
    {
        Bytes out;
        out.u16(name);
        out.u8(team);
        out.u8(squad);
        out.u16(flags);
        out.u32(kit);
        out.u32(spawnGroup);
        out.u32(spawnAtTick);
        out.u32(ping);
        out.u32(soldier);
        out.u32(vehicle);
        out.u32(score);
        for (int i = 0; i < 6; ++i)
            out.u32(counts[i]);
        out.u32(rank);
        return out;
    }
};

struct SquadRow
{
    std::string name;
    bool locked;
    std::uint32_t leader, spawnGroup;

    Bytes bytes() const
    {
        Bytes out;
        out.text(name);
        out.u8(locked ? 1 : 0);
        out.u32(leader);
        out.u32(spawnGroup);
        return out;
    }
};

struct FlagRow
{
    std::uint32_t id;
    std::uint8_t team, state;
    float counter;
};

struct RoundRow
{
    std::uint8_t status, begin;
    float nextChange;
    std::uint8_t winner, victory;
    std::uint32_t tickets[2];
    std::vector<FlagRow> flags;

    Bytes bytes() const
    {
        Bytes out;
        out.u8(status);
        out.u8(begin);
        out.f32(nextChange);
        out.u8(winner);
        out.u8(victory);
        out.u32(tickets[0]);
        out.u32(tickets[1]);
        out.u8(static_cast<std::uint32_t>(flags.size()));
        for (std::size_t i = 0; i < flags.size(); ++i)
        {
            out.u32(flags[i].id);
            out.u8(flags[i].team);
            out.u8(flags[i].state);
            out.f32(flags[i].counter);
        }
        return out;
    }
};

struct ActionRow
{
    std::uint32_t index;
    std::int16_t axis[6];
    std::uint32_t buttonsLow, buttonsHigh;
    std::uint8_t flag;

    Bytes bytes() const
    {
        Bytes out;
        out.u32(index);
        for (int i = 0; i < 6; ++i)
            out.u16(static_cast<std::uint32_t>(axis[i]));
        out.u32(buttonsLow);
        out.u32(buttonsHigh);
        out.u8(flag);
        return out;
    }
};

struct EffectRow
{
    std::uint32_t object;
    std::uint16_t name;
    std::uint32_t parent;
    float place[12];

    Bytes bytes() const
    {
        Bytes out;
        out.u32(object);
        out.u16(name);
        out.u32(parent);
        out.f32(place, 12);
        return out;
    }
};

struct SoundRow
{
    std::uint16_t file;
    std::uint32_t sample;
    bool placed;
    float place[3];

    Bytes bytes() const
    {
        Bytes out;
        out.u16(file);
        out.u32(sample);
        out.u8(placed ? 1 : 0);
        out.f32(place, 3);
        return out;
    }
};

struct DrawnRow
{
    std::uint32_t object;
    std::uint16_t network, name;
    float place[12];

    Bytes bytes() const
    {
        Bytes out;
        out.u32(object);
        out.u16(network);
        out.u16(name);
        out.f32(place, 12);
        return out;
    }
};

struct FrameRow
{
    std::uint32_t microseconds;
    float place[12], openingAngle, aspect, nearPlane, farPlane;

    /// drawn is the list of what was drawn, or null for a frame that has none.
    Bytes bytes(const Bytes* drawn) const
    {
        Bytes out;
        out.u32(microseconds);
        out.f32(place, 12);
        out.f32(openingAngle);
        out.f32(aspect);
        out.f32(nearPlane);
        out.f32(farPlane);
        out.u8(drawn ? 1 : 0);
        if (drawn)
            out.append(*drawn);
        return out;
    }
};

/// A display variable: its type, then its value.
inline Bytes displayNumber(DisplayType type, std::uint32_t bits)
{
    Bytes out;
    out.u8(type);
    if (type == kBool)
        out.u8(bits);
    else
        out.u32(bits);
    return out;
}

inline Bytes displayText(const char* text)
{
    Bytes out;
    out.u8(kText);
    out.text(text ? text : "");
    return out;
}

/// Wide text as one u32 for each character, whatever size the compiler gives wchar_t.
inline Bytes displayText(const wchar_t* text)
{
    Bytes characters;
    for (; text && *text; ++text)
        characters.u32(static_cast<std::uint32_t>(*text));
    Bytes out;
    out.u8(kWideText);
    out.block(characters.bytes().data(), characters.size());
    return out;
}

/// Gives every name a number, counted from 0 through the whole file, and hands over the new ones.
class Names
{
public:
    std::uint16_t of(const std::string& name)
    {
        const std::map<std::string, std::uint16_t>::const_iterator known = m_index.find(name);
        if (known != m_index.end())
            return known->second;
        if (m_index.size() == kNone)
            return kNone;
        const std::uint16_t index = static_cast<std::uint16_t>(m_index.size());
        m_index[name] = index;
        m_fresh.push_back(name);
        return index;
    }
    Bytes takeNew()
    {
        Bytes out;
        out.u16(static_cast<std::uint32_t>(m_fresh.size()));
        for (std::size_t i = 0; i < m_fresh.size(); ++i)
            out.text(m_fresh[i]);
        m_fresh.clear();
        return out;
    }

private:
    std::map<std::string, std::uint16_t> m_index;
    std::vector<std::string> m_fresh;
};

/// Keeps what the file already says about each thing, so a tick holds only what changed. A parked
/// vehicle would otherwise be written 18,000 times in ten minutes.
class Changes
{
public:
    void see(std::uint32_t id, const Bytes& state)
    {
        m_seen.insert(id);
        std::vector<std::uint8_t>& last = m_last[id];
        if (last == state.bytes())
            return;
        last = state.bytes();
        m_changed.u32(id);
        m_changed.append(state);
        ++m_changedCount;
    }
    /// The changed things, then the ids of those not seen since the last call.
    Bytes take()
    {
        Bytes out;
        out.u32(m_changedCount);
        out.append(m_changed);
        Bytes gone;
        std::uint32_t goneCount = 0;
        for (std::map<std::uint32_t, std::vector<std::uint8_t> >::iterator it = m_last.begin(); it != m_last.end();)
            if (m_seen.count(it->first))
                ++it;
            else
            {
                gone.u32(it->first);
                ++goneCount;
                m_last.erase(it++);
            }
        out.u32(goneCount);
        out.append(gone);
        m_seen.clear();
        m_changed = Bytes();
        m_changedCount = 0;
        return out;
    }

private:
    std::map<std::uint32_t, std::vector<std::uint8_t> > m_last;
    std::set<std::uint32_t> m_seen;
    Bytes m_changed;
    std::uint32_t m_changedCount = 0;
};

/// Things that happened since the last tick, in their order.
class Events
{
public:
    void add(const Bytes& event)
    {
        ++m_count;
        m_bytes.append(event);
    }
    Bytes take()
    {
        Bytes out;
        out.u32(m_count);
        out.append(m_bytes);
        m_bytes = Bytes();
        m_count = 0;
        return out;
    }

private:
    Bytes m_bytes;
    std::uint32_t m_count = 0;
};

} // namespace clientrecord

#endif // CLIENTRECORD_FORMAT_H
