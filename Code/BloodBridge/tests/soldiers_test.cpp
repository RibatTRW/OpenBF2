// Intent: the client shows each soldier with the kit, weapon and aim the server gives them. This
// writes made-up soldiers the way the server does, through Wire.h, and the same soldiers as the
// server's log has them. `bridge soldiers` and `bridge compare` read both on the client's side.
//
//   soldiers_test RECORDING LOG

#include "../Wire.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

const char* const kNamesSent[] = { "doll", "red_scout", "red_healer", "blue_gunner", "toy_rifle", "toy_pistol", "toy_spade" };
const std::uint16_t kKitsAt = 1;
const std::uint16_t kWeaponsAt = 4;

std::uint32_t bits(float v)
{
    std::uint32_t b;
    std::memcpy(&b, &v, sizeof b);
    return b;
}

void record(std::FILE* f, std::uint64_t us, const std::vector<std::uint8_t>& message)
{
    for (int i = 0; i < 8; ++i)
        std::fputc(static_cast<int>(us >> (8 * i) & 0xFF), f);
    for (int i = 0; i < 4; ++i)
        std::fputc(static_cast<int>(message.size() >> (8 * i) & 0xFF), f);
    std::fwrite(message.data(), 1, message.size(), f);
}

const char* nameOr(std::uint16_t index) { return index == bloodbridge::kNoId ? "-" : kNamesSent[index]; }

} // namespace

int main(int argc, char** argv)
{
    using namespace bloodbridge;
    std::FILE* recording = argc == 3 ? std::fopen(argv[1], "wb") : nullptr;
    std::FILE* log = argc == 3 ? std::fopen(argv[2], "w") : nullptr;
    if (!recording || !log)
    {
        std::fprintf(stderr, "soldiers_test RECORDING LOG\n");
        return 2;
    }
    std::fputs("BF2REC01", recording);

    Writer names(kNames);
    names.u16(0);
    names.u16(sizeof kNamesSent / sizeof *kNamesSent);
    for (const char* name : kNamesSent)
        names.text(name);
    record(recording, 1000, names.bytes());

    for (std::uint32_t tick = 1; tick <= 40; ++tick)
    {
        Writer w(kState);
        w.u32(tick);
        w.u16(100);
        w.u16(100);
        w.u8(0);
        // The player's own part, before the spawn.
        w.u16(kNoId);
        w.u8(0);
        w.f32(0.0f);
        w.u16(0);
        w.u16(0);
        w.u16(kNoId);
        w.u8(0);
        w.f32(0.0f);
        w.u16(14);
        for (std::uint16_t i = 0; i < 14; ++i)
        {
            Entity e = {};
            e.id = static_cast<std::uint16_t>(500 + i);
            e.kind = i == 5 ? kVehicle : i == 9 ? kProjectile : kSoldier;
            e.team = static_cast<std::uint8_t>(1 + i % 2);
            e.position[0] = 3.7f * i - 0.13f * tick;
            e.position[1] = 24.3f;
            e.position[2] = -8.1f * i;
            e.rotation[0] = 25.0f * i - 180.0f;
            const bool dead = i == 12 && tick > 20;
            e.health = dead ? 0.0f : 100.0f;
            e.soldier.kit = dead ? kNoId : static_cast<std::uint16_t>(kKitsAt + i % 3);
            e.soldier.kitNumber = static_cast<std::uint8_t>(dead ? 0 : 19 * i % 256);
            // Soldiers change their weapon and aim while they live.
            e.soldier.weapon = dead ? kNoId : static_cast<std::uint16_t>(kWeaponsAt + (i + tick / 10) % 3);
            e.soldier.aim = -70.0f + 3.3f * ((i * 7 + tick) % 43);
            e.soldier.zoom = static_cast<std::uint8_t>(dead ? 0 : (i + tick / 7) % 4);
            writeEntity(w, e);
            if (e.kind == kSoldier)
                std::fprintf(log, "%u %u %u %u %u %s %d %s %u %d bot\n", tick, e.id, bits(e.position[0]),
                             bits(e.position[1]), bits(e.position[2]), nameOr(e.soldier.kit), e.soldier.kitNumber,
                             nameOr(e.soldier.weapon), bits(e.soldier.aim), e.soldier.zoom);
        }
        record(recording, 1000 + 33333ull * tick, w.bytes());
    }
    const bool written = !std::ferror(recording) && !std::ferror(log);
    return std::fclose(recording) == 0 && std::fclose(log) == 0 && written ? 0 : 1;
}
