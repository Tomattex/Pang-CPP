"""Turns the "pixpang.exe+0x..." offsets of a crash report into function names
using the linker map. Usage:

    python tools/resolve_crash.py build/bin/pixpang.map 0x6D8D0 0x24CC98 ...
"""
import bisect
import re
import sys


def load(map_path):
    base = 0x140000000
    syms = []
    with open(map_path, encoding="latin-1") as f:
        for line in f:
            m = re.match(r"\s*Preferred load address is ([0-9a-fA-F]+)", line)
            if m:
                base = int(m.group(1), 16)
            m = re.match(r"\s*[0-9a-fA-F]{4}:[0-9a-fA-F]+\s+(\S+)\s+([0-9a-fA-F]{8,16})\s+(?:f\s+)?(?:i\s+)?(\S+)", line)
            if m:
                addr = int(m.group(2), 16)
                if addr >= base:
                    syms.append((addr - base, m.group(1), m.group(3)))
    syms.sort()
    return syms


def main():
    syms = load(sys.argv[1])
    keys = [s[0] for s in syms]
    for arg in sys.argv[2:]:
        rva = int(arg.split("+")[-1], 16)
        i = bisect.bisect_right(keys, rva) - 1
        if i < 0:
            print(f"{arg}: ?")
            continue
        off, name, obj = syms[i]
        print(f"{arg}: {name} +0x{rva - off:X}  ({obj})")


if __name__ == "__main__":
    main()
