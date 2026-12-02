#!/usr/bin/env python3
"""vt.py -- function tables in the unpacked image (2026-12-02, DRK-022).

    python vt.py find <function address>             where that address is stored (4-byte aligned): its tables
    python vt.py slots <table address> <offset> ...  the function at each offset of a table

Addresses in hex, offsets in decimal. Example: the mesh draw sub_825C4C50 is the + 104 entry of its class, so
`find 825C4C50` gives 0x8208DE88, the table starts at 0x8208DE20, and `slots 8208DE20 28 44 100 104` names the
functions the engine calls on a mesh model.
"""
import struct
import sys

import img


def find(address):
    data = img.data()
    needle = struct.pack('>I', address)
    at = 0
    while True:
        at = data.find(needle, at)
        if at < 0:
            return
        if at % 4 == 0:
            print(hex(img.va_of_off(at)))
        at += 1


def slots(table, offsets):
    for offset in offsets:
        value = struct.unpack('>I', img.rd(table + offset, 4))[0]
        print('+%d sub_%08X' % (offset, value))


def main(argv):
    if len(argv) >= 2 and argv[0] == 'find':
        find(int(argv[1], 16))
    elif len(argv) >= 3 and argv[0] == 'slots':
        slots(int(argv[1], 16), [int(a) for a in argv[2:]])
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main(sys.argv[1:])
