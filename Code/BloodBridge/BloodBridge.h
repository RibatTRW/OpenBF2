// The server half of the local bridge between the C++ server and a client written in Blood.
// Code/BloodBridge/README.md holds the message layout.

#ifndef BLOODBRIDGE_BLOODBRIDGE_H
#define BLOODBRIDGE_BLOODBRIDGE_H

namespace bloodbridge {

/// One simulation step seen by the bridge. Construct it immediately before IGame::update and
/// let it go out of scope immediately after.
///
/// Construction reads the client's messages and queues the player's input for this step.
/// Destruction sends the state the step produced. Both do nothing unless the environment
/// variable BF2_BLOOD_BRIDGE names a socket path.
class Step
{
public:
    explicit Step(int ticks);
    ~Step();

private:
    Step(const Step&);
    Step& operator=(const Step&);
};

} // namespace bloodbridge

#endif // BLOODBRIDGE_BLOODBRIDGE_H
