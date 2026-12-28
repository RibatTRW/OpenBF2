// [TEMP] Checks the retail fix "Vehicles with more than eight seats end the server"
// (docs/retail-fixes.md): Project Reality's landing craft and trucks have up to 36 seats.
#include "../../BF2/AI/AIInterface/BFKnowledge/AITemplateUnit.cpp"

#include "../../BF2/Game/Main/BF2Log.h"
#include "../../BF2/IO/Console/Console.h"

#include <cstdio>
#include <cstdlib>

using namespace dice::hfe;

// The log and console stay absent, as before the server has made them: the report goes to stderr,
// and Core/Debug.cpp ends the process at an Error.
namespace dice { namespace hfe {
io::OldConsole* io::mainConsole;
void BF2Log::addLogEntry(DebugType, const std::string&) { std::abort(); }
void BF2Log::flushWrite() { std::abort(); }
void BF2Log::debugCallback(DebugType, const std::string&, const std::string&, int, const std::string&,
                           const std::string&, const std::string&, void*) { std::abort(); }
}}

static unsigned failures;

static void expect(bool held, const char* what, int seat)
{
    if (held)
        return;
    ++failures;
    std::printf("FAILED: %s (seat %d)\n", what, seat);
}

int main()
{
    const io::PlayerInputMap keys[8] = {
        io::PIPositionSelect1, io::PIPositionSelect2, io::PIPositionSelect3, io::PIPositionSelect4,
        io::PIPositionSelect5, io::PIPositionSelect6, io::PIPositionSelect7, io::PIPositionSelect8 };
    for (int seat = 0; seat < 8; ++seat)
        expect(ai::pcoIdToPositionSelect(seat) == keys[seat], "the first eight seats keep their keys", seat);
    for (int seat = 8; seat < 36; ++seat)
        expect(ai::pcoIdToPositionSelect(seat) == io::PINone, "a later seat has no key", seat);
    if (failures == 0)
        std::puts("seat keys: 36 seats checked");
    return failures != 0;
}
