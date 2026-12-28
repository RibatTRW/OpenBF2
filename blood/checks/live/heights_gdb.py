# Run inside gdb (-x): records HeightmapCluster::getHeightInWorldCoords(x, z) calls and their answers
# from a running C++ game, as 12-byte records of x, z, answer (raw float bits).
import os
import struct

import gdb

LIMIT = int(os.environ["BF2_HEIGHTS_LIMIT"])
out = open(os.environ["BF2_HEIGHTS_OUT"], "wb")
count = 0


def bits(register):
    return int(gdb.parse_and_eval(f"${register}.v4_int32[0]")) & 0xFFFFFFFF


class Answer(gdb.FinishBreakpoint):
    def __init__(self, x, z):
        super().__init__(gdb.newest_frame(), internal=True)
        self.x, self.z = x, z

    def stop(self):
        global count
        out.write(struct.pack("<III", self.x, self.z, bits("xmm0")))
        count += 1
        # Stopping hands control back to the script below, which may remove breakpoints; a stop handler may not.
        return count >= LIMIT


class Call(gdb.Breakpoint):
    def stop(self):
        # The System V ABI passes the two floats in xmm0 and xmm1.
        Answer(bits("xmm0"), bits("xmm1"))
        return False


for setting in ("pagination off", "print thread-events off", "confirm off", "breakpoint pending on"):
    gdb.execute(f"set {setting}")
# Signals a game raises in normal running would otherwise end the recording early.
for signal in ("SIGPIPE", "SIGUSR1", "SIGUSR2"):
    gdb.execute(f"handle {signal} nostop noprint pass")
call = Call("dice::hfe::world::HeightmapCluster::getHeightInWorldCoords(float, float) const", internal=True)
gdb.execute("run")
call.delete()
out.flush()
print(f"recorded {count} height calls")
while gdb.selected_inferior().pid:
    gdb.execute("continue")
