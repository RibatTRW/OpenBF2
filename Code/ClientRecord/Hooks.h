// [CHOSEN, not recovered] What the client tells its recorder (README.md in this folder).
//
// The client's parts are separate images with globals of their own, so the calls are plain C functions.
// They are weak: a program that compiles one of these sources without the recorder still links.
// Every function returns at once unless BF2_CLIENT_RECORD names a file.

#ifndef CLIENTRECORD_HOOKS_H
#define CLIENTRECORD_HOOKS_H

#if defined(BF2_LINUX_CLIENT)

extern "C" {
/// The payload of a packet, before the client reads it.
__attribute__((weak)) void bf2ClientRecordReceived(const unsigned char* bytes, unsigned int bits);
/// The payload of a packet, as the client hands it to its connection.
__attribute__((weak)) void bf2ClientRecordSent(const unsigned char* bytes, unsigned int bits);
/// A PlayerAction, as it was queued for sending.
__attribute__((weak)) void bf2ClientRecordAction(const void* action);
/// The end of a client step; ticks is 0 for a frame between two ticks.
__attribute__((weak)) void bf2ClientRecordStep(int ticks);
/// A world::IObject effect bundle that starts.
__attribute__((weak)) void bf2ClientRecordEffect(void* bundle);
/// A sound sample that was given to the player of sounds; position is three floats or null.
__attribute__((weak)) void bf2ClientRecordSound(const char* file, int index, const float* position);
/// A world::IObject the renderer draws in this frame.
__attribute__((weak)) void bf2ClientRecordDrawn(void* object);
/// The end of a frame.
__attribute__((weak)) void bf2ClientRecordFrame();
/// The end of the client. Quitting skips exit(), so the recording would stay without its end mark.
__attribute__((weak)) void bf2ClientRecordEnd();
}

#define CLIENT_RECORD(call, ...) (bf2ClientRecord##call ? bf2ClientRecord##call(__VA_ARGS__) : (void)0)

#else
#define CLIENT_RECORD(call, ...) ((void)0)
#endif

namespace clientrecord {

/// Ends the step however GameClient::update returns.
struct Step
{
    explicit Step(int steps) : ticks(steps) {}
    ~Step() { CLIENT_RECORD(Step, ticks); }
    int ticks;
};

} // namespace clientrecord

#endif // CLIENTRECORD_HOOKS_H
