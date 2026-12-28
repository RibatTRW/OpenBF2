#!/usr/bin/env python3
"""Compare the C++ SwiffPlayer oracle output with the Blood driver output.

Both sides log one block per call: the result line first, then every host call in order.
Numbers are compared as float values because the two sides format them differently.
"""
import re
import sys


def normalize(line):
    if line.startswith("RESULT "):
        line = line[7:]
    line = re.sub(r"R:N:([^,\]\s]+)", lambda m: "R:N:" + repr(float(m.group(1))), line)
    line = re.sub(r"(?<![A-Za-z])F:([^,\]\s]+)", lambda m: "F:" + repr(float(m.group(1))), line)
    return line


def main():
    if len(sys.argv) != 3:
        print("usage: compare.py CPP_OUT BLOOD_OUT", file=sys.stderr)
        return 2
    a = [normalize(x) for x in open(sys.argv[1]).read().splitlines()]
    b = [normalize(x) for x in open(sys.argv[2]).read().splitlines()]
    if a == b:
        print("0 differences over %d lines" % len(a))
        return 0
    import difflib
    for line in difflib.unified_diff(a, b, "cpp", "blood", lineterm="", n=0):
        print(line)
    return 1


if __name__ == "__main__":
    sys.exit(main())
