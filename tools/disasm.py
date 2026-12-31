#!/usr/bin/env python3
"""MIPS aus einem RAM-Abbild lesen:  disasm.py <abbild.ram> <adresse> [anzahl]
                                     disasm.py <abbild.ram> --func <adresse>"""
import sys

from capstone import CS_ARCH_MIPS, CS_MODE_LITTLE_ENDIAN, CS_MODE_MIPS32, Cs

BASE = 0x80000000


def main():
    ram = open(sys.argv[1], "rb").read()
    md = Cs(CS_ARCH_MIPS, CS_MODE_MIPS32 | CS_MODE_LITTLE_ENDIAN)
    md.skipdata = True
    if sys.argv[2] == "--func":
        hit = int(sys.argv[3], 16)
        start = hit
        # Anfang = Stack anlegen (addiu sp, sp, -n), Ende = jr ra
        while not (ram[start - BASE + 2:start - BASE + 4] == b"\xbd\x27" and ram[start - BASE + 1] >= 0x80):
            start -= 4
        end = hit
        while ram[end - BASE:end - BASE + 4] != b"\x08\x00\xe0\x03":
            end += 4
        count = (end + 8 - start) // 4
    else:
        start = int(sys.argv[2], 16)
        count = int(sys.argv[3]) if len(sys.argv) > 3 else 40
    for i in md.disasm(ram[start - BASE:start - BASE + 4 * count], start):
        print(f"{i.address:08X}  {i.mnemonic:8} {i.op_str}")


main()
