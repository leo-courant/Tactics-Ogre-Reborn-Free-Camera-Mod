#!/usr/bin/env python3
"""Decrypt a Tactics Ogre Reborn data file (Data/**/*.dat) for analysis (ticket 12).

Port of DataBogoCrypt.Decrypt from gibbed's Gibbed.LetUsClingTogether (zlib licence):
deshift by 3 bits, XOR with a 60-byte table from seed 8, then XOR all but the first
16 bytes with a 68-byte table seeded by byte 15. Analysis only: like the unwrapped exe
(ADR 0001), decrypted files stay out of git, and the mod never ships them.

  decrypt.py IN.dat OUT.bin
"""
import sys

T2 = bytes.fromhex(
    "B0BC6D19E514B6EAF4CB16B17DE57FB50B7C5EC42D4F3199679819E82858DEC9"
    "C19BC98334C4648536FA0EDEFBE7689971323436E5017D635C81777C")
T3 = bytes.fromhex(
    "C65398EDD0AAE01B43311632CE0D52577B720FFBB7A9C6F1F1722C895FB21BFA"
    "A8DBE3E241B5BEC95DAEC621E4D2887497264F877AF0697AB77E1509BA55ADCA"
    "B1603476")


def xor_table(b, off, table, seed):
    n = len(table) // 4
    idx = seed
    o = off
    while o + 4 <= len(b):
        idx %= n
        t = idx * 4
        idx += 1
        b[o] ^= table[t]; b[o+1] ^= table[t+1]; b[o+2] ^= table[t+2]; b[o+3] ^= table[t+3]
        o += 4


def deshift(b, shift):
    # rotate the whole buffer left by `shift` bits
    v = int.from_bytes(b, 'big')
    bits = len(b) * 8
    v = ((v << shift) | (v >> (bits - shift))) & ((1 << bits) - 1)
    b[:] = v.to_bytes(len(b), 'big')


def decrypt(data):
    b = bytearray(data)
    deshift(b, 3)
    xor_table(b, 0, T2, 8)
    # second pass covers bytes 16.. in 4-byte steps, relative to offset 16
    tail = b[16:]
    xor_table(tail, 0, T3, b[15] & 0x7F)
    b[16:] = tail
    return bytes(b)


if __name__ == '__main__':
    open(sys.argv[2], 'wb').write(decrypt(open(sys.argv[1], 'rb').read()))
