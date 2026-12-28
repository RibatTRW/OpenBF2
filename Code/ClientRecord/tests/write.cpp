// Writes a short made-up recording through Format.h, the code the client writes with.
//   write FILE [hit-points]
// The rows are two ticks of a soldier who walks beside a jeep, fires and then dies. test_reading.py
// types the same values and expects read.py to give them back.

#include "../Format.h"

#include <cstdio>
#include <cstdlib>

using namespace clientrecord;

namespace {

ObjectRow soldier(float north, float hitPoints)
{
    const ObjectRow row = { kSoldier, 1027, 0, kNobody, 0x20001,
        { 0, 0, 1, 0, 1, 0, -1, 0, 0, -412.5f, 27.25f, north }, { 0, 0, 5.5f }, { 0, 0.125f, 0 }, hitPoints, 2 };
    return row;
}

const ObjectRow jeep = { kVehicle, 512, 1, kNobody, 1,
    { 1, 0, 0, 0, 1, 0, 0, 0, 1, -400, 26, 310 }, { 0, 0, 0 }, { 0, 0, 0 }, 900, 1 };

} // namespace

int main(int count, char** words)
{
    if (count < 2)
        return 2;
    const float hitPoints = count > 2 ? static_cast<float>(std::atof(words[2])) : 87.5f;
    std::FILE* const file = std::fopen(words[1], "wb");
    if (!file)
        return 1;
    Bytes all = header();
    Changes objects, weapons, players, squads, display;

    {
        Bytes groups[kGroups];
        Names names;
        names.of("made_up_soldier");
        names.of("made_up_jeep");
        names.of("made_up_rifle");
        names.of("Recorder");
        names.of("MadeUpVariable");
        names.of("MadeUpText");
        names.of("MadeUpWideText");
        names.of("made/up/shot.wav");
        names.of("made_up_flash");
        Events received, actions, effects, sounds, frames, drawn;
        Bytes packet;
        packet.block("\x01\x00\xFF", 3);
        received.add(packet);
        packet = Bytes();
        packet.block("", 0);
        received.add(packet);
        const ActionRow action = { 4000000000u, { -32768, 0, 32767, -1, 1, 2 }, 0x80000001u, 0x40000000u, 1 };
        actions.add(action.bytes());

        objects.see(70, soldier(300.75f, hitPoints).bytes());
        objects.see(71, jeep.bytes());
        const OwnRow own = { 5, 70, 70, 0, { 72, kNobody, kNobody }, 3, 0.75f, true, 1.25f };
        const WeaponRow rifle = { kNone, 2, 70, 29, 4, kWeaponFiring, 3210, 0.5f, 1.5f, 1 };
        weapons.see(72, rifle.bytes());
        const PlayerRow player = { 3, 2, 1, kAlive | kConnected | kLocal, 0, 103, 0, 31, 70, 70, 14,
            { 1, 2, 3, 4, 5, static_cast<std::uint32_t>(-6) }, 7 };
        players.see(5, player.bytes());
        const SquadRow squad = { "Alpha", true, 5, 12 };
        squads.see(201, squad.bytes());
        RoundRow round = { 1, 0, 12.5f, 0, 0, { 400, 380 }, {} };
        const FlagRow flag = { 103, 2, 1, 0.25f };
        round.flags.push_back(flag);
        const EffectRow effect = { 90, 8, 72, { 1, 0, 0, 0, 1, 0, 0, 0, 1, -412, 28.5f, 301 } };
        effects.add(effect.bytes());
        const SoundRow shot = { 7, 2, true, { -412, 28.5f, 301 } };
        sounds.add(shot.bytes());
        display.see(4, displayNumber(kInt, static_cast<std::uint32_t>(-29)));
        display.see(5, displayText("29 / 4"));
        display.see(6, displayText(L"29 \u2014 4"));
        const DrawnRow seen = { 71, 512, 1, { 1, 0, 0, 0, 1, 0, 0, 0, 1, -400, 26, 310 } };
        drawn.add(seen.bytes());
        FrameRow frame = { 16667, { 0, 0, 1, 0, 1, 0, -1, 0, 0, -412.5f, 28.75f, 300.75f }, 1.25f, 1.5f, 0.0625f, 800 };
        const Bytes list = drawn.take();
        frames.add(frame.bytes(&list));
        frame.microseconds = 33334;
        frames.add(frame.bytes(nullptr));

        groups[kNames] = names.takeNew();
        groups[kReceived] = received.take();
        groups[kActions] = actions.take();
        groups[kSent] = Events().take();
        groups[kObjects] = objects.take();
        groups[kOwn] = own.bytes();
        groups[kWeapons] = weapons.take();
        groups[kPlayers] = players.take();
        groups[kSquads] = squads.take();
        groups[kRound] = round.bytes();
        groups[kEffects] = effects.take();
        groups[kSounds] = sounds.take();
        groups[kDisplay] = display.take();
        groups[kFrames] = frames.take();
        all.append(tickBytes(3200, 1, groups));
    }
    {
        // The jeep stands still, the rifle and the squad are gone, and nothing else is known.
        Bytes groups[kGroups];
        groups[kNames] = Names().takeNew();
        objects.see(70, soldier(301, 0).bytes());
        objects.see(71, jeep.bytes());
        groups[kObjects] = objects.take();
        groups[kWeapons] = weapons.take();
        groups[kPlayers] = players.take();
        groups[kSquads] = squads.take();
        groups[kDisplay] = display.take();
        const Group events[] = { kReceived, kActions, kSent, kEffects, kSounds, kFrames };
        for (Group group : events)
            groups[group] = Events().take();
        all.append(tickBytes(3202, 2, groups));
    }
    all.append(endMark());
    const bool whole = std::fwrite(all.bytes().data(), 1, all.size(), file) == all.size();
    return std::fclose(file) == 0 && whole ? 0 : 1;
}
