// Intent: the bridge contract (Code/BloodBridge/README.md). The server acts on exactly the input
// the client wrote and refuses anything damaged. blood/pkg/bridge/bridge_tests.blood pins the same
// thirty bytes from the client's side.

#include "../Wire.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void expect(bool ok, const char* what)
{
    if (ok)
        return;
    std::printf("FAILED: %s\n", what);
    ++failures;
}

// Typed from the README: sequence 258, fire and sprint, forward 1, sideways -0.5, yaw 90.25,
// pitch -3, weapon 3, kit 2, spawn point 513.
const std::uint8_t kSample[bloodbridge::kInputSize] = {
    1, 16, 2, 1, 0, 0, 33, 0, 0, 0, 0, 0, 128, 63, 0, 0, 0, 191, 0, 128, 180, 66, 0, 0, 64, 192, 3, 2, 1, 2,
};

bool refused(std::vector<std::uint8_t> bytes)
{
    bloodbridge::Input in = {};
    in.sequence = 77;
    return !bloodbridge::readInput(bytes.data(), bytes.size(), in) && in.sequence == 77;
}

} // namespace

int main()
{
    using namespace bloodbridge;
    const std::vector<std::uint8_t> good(kSample, kSample + kInputSize);

    Input in = {};
    expect(readInput(good.data(), good.size(), in), "the sample is read");
    expect(in.sequence == 258 && in.buttons == (kButtonFire | kButtonSprint), "sequence and buttons");
    expect(in.forward == 1.0f && in.sideways == -0.5f, "movement");
    expect(in.yaw == 90.25f && in.pitch == -3.0f, "view");
    expect(in.weaponSlot == 3 && in.kit == 2 && in.spawnPoint == 513, "choices");

    for (std::size_t size = 0; size < good.size(); ++size)
        expect(refused(std::vector<std::uint8_t>(good.begin(), good.begin() + size)), "a message cut short is refused");
    std::vector<std::uint8_t> bad = good;
    bad.push_back(0);
    expect(refused(bad), "a message with a byte left over is refused");
    bad = good;
    bad[0] = 2;
    expect(refused(bad), "another version is refused");
    bad = good;
    bad[1] = 1;
    expect(refused(bad), "another type is refused");
    for (std::size_t at = 10; at < 26; at += 4)
    {
        bad = good;
        bad[at + 2] = 0xC0;
        bad[at + 3] = 0x7F;
        expect(refused(bad), "a number that is not finite is refused");
    }

    if (failures == 0)
        std::printf("wire_test: passed\n");
    return failures ? 1 : 0;
}
