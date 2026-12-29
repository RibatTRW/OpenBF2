// [CHOSEN, not recovered] Retail fix "Vehicles with more than eight seats end the server"
// (docs/retail-fixes.md).
#ifndef AI_AIDLL_AI_AIUTILS_SEATSELECTKEY_H
#define AI_AIDLL_AI_AIUTILS_SEATSELECTKEY_H

#include "../AIKnowledge/IPIUnit.h"
#include "../AIKnowledge/Information.h"

namespace dice {
namespace hfe {
namespace ai {

// Whether a bot already in the vehicle can change to this seat. Only the first eight seats of a
// vehicle have a position-select input. The input mask and setInput both reject PINone, so a
// change plan for a seat without one must never be built.
inline bool hasSelectKey(Information* seat)
{
    IPIUnit* const unit = seat->getUnit();
    return !unit || unit->getSelectKey() != io::PINone;
}

} // namespace ai
} // namespace hfe
} // namespace dice

#endif // AI_AIDLL_AI_AIUTILS_SEATSELECTKEY_H
