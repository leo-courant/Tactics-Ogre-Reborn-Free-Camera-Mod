"""Unwrap a SteamStub v3.1 x64 exe for local analysis only (see docs/adr/0001).

A port of the code-section steps of Steamless v3.1.0.5 (atom0s), Variant31.x64:
XOR-decode the 0xF0-byte header just before the entry point, AES-256 decrypt the
code section (IV rebuilt by ECB-decrypting the stored IV, the 16 stolen bytes
prepended, CBC, no padding), restore the original entry point.

Unlike Steamless it patches the file in place rather than rebuilding sections:
the .bind section stays, which is harmless for static analysis.

Usage: python unwrap_steamstub.py <wrapped.exe> <out.exe>   (needs pycryptodome, pefile)
"""

import struct
import sys

import pefile
from Crypto.Cipher import AES

HEADER_SIZE = 0xF0
SIGNATURE = 0xC0DEC0DF
FLAG_NO_ENCRYPTION = 0x04


def steam_xor(data: bytearray, size: int, key: int = 0) -> int:
    offset = 0
    if key == 0:
        key = struct.unpack_from("<I", data, 0)[0]
        offset = 4
    for x in range(offset, size, 4):
        val = struct.unpack_from("<I", data, x)[0]
        struct.pack_into("<I", data, x, val ^ key)
        key = val
    return key


def parse_header(h: bytes) -> dict:
    fields = struct.unpack_from("<IIQQIIQIIIIIIIIQQ", h, 0)
    names = [
        "XorKey", "Signature", "ImageBase", "AddressOfEntryPoint", "BindSectionOffset",
        "Unknown0000", "OriginalEntryPoint", "Unknown0001", "PayloadSize", "DRMPDllOffset",
        "DRMPDllSize", "SteamAppId", "Flags", "BindSectionVirtualSize", "Unknown0002",
        "CodeSectionVirtualAddress", "CodeSectionRawSize",
    ]
    hdr = dict(zip(names, fields))
    off = struct.calcsize("<IIQQIIQIIIIIIIIQQ")
    hdr["AES_Key"] = h[off:off + 0x20]
    hdr["AES_IV"] = h[off + 0x20:off + 0x30]
    hdr["StolenData"] = h[off + 0x30:off + 0x40]
    return hdr


def main(src: str, dst: str) -> None:
    raw = bytearray(open(src, "rb").read())
    pe = pefile.PE(data=bytes(raw), fast_load=True)
    ep_off = pe.get_offset_from_rva(pe.OPTIONAL_HEADER.AddressOfEntryPoint)

    header = bytearray(raw[ep_off - HEADER_SIZE:ep_off])
    steam_xor(header, HEADER_SIZE)
    hdr = parse_header(bytes(header))
    if hdr["Signature"] != SIGNATURE:
        sys.exit(f"not SteamStub v3.1 x64 (signature {hdr['Signature']:#x}); TLS-callback variant not handled")

    print(f"appid={hdr['SteamAppId']} flags={hdr['Flags']:#x} "
          f"OEP rva={hdr['OriginalEntryPoint']:#x} code va={hdr['CodeSectionVirtualAddress']:#x}")
    if hdr["Flags"] & FLAG_NO_ENCRYPTION:
        sys.exit("code section is not encrypted; nothing to decrypt")

    code_rva = hdr["CodeSectionVirtualAddress"]
    sec = next(s for s in pe.sections
               if s.VirtualAddress <= code_rva < s.VirtualAddress + max(s.Misc_VirtualSize, s.SizeOfRawData))
    start, size = sec.PointerToRawData, sec.SizeOfRawData

    iv = AES.new(hdr["AES_Key"], AES.MODE_ECB).decrypt(hdr["AES_IV"])
    blob = hdr["StolenData"] + bytes(raw[start:start + size])
    blob += b"\0" * (-len(blob) % 16)
    plain = AES.new(hdr["AES_Key"], AES.MODE_CBC, iv).decrypt(blob)
    raw[start:start + size] = plain[:size]

    # Restore the original entry point and clear the checksum.
    opt = pe.OPTIONAL_HEADER.get_file_offset()
    struct.pack_into("<I", raw, opt + 0x10, hdr["OriginalEntryPoint"] & 0xFFFFFFFF)
    struct.pack_into("<I", raw, opt + 0x40, 0)
    open(dst, "wb").write(raw)
    print(f"decrypted {sec.Name.rstrip(bytes(1)).decode()} ({size:#x} bytes) -> {dst}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
