#!/usr/bin/env python3
"""ntdetisa.py - make the Server 2003 SP2 NTDETECT.COM report the ISA bus first

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/ntdetisa.py NTDETECT.COM OUT.COM

Input: the NTDETECT.COM of the USB-patched Windows Server 2003 SP2 (5.2.3790.3959)
loader pair that the NTCPU / NTPAE patcher installs (47772 bytes, SHA-256 below).

Why: that loader pair is what boots Windows NT 3.1 with more than 64 MB, and it
brings the Server 2003 hardware detector with it.  The detector builds the adapter
list as  "PCI BIOS", "PCI", "APM", ["PNP BIOS"], "ISA", "ACPI BIOS".  Windows NT 3.1
Setup takes its bus type from the FIRST entry only: SETUPDLL!GetMyBusType reads
the Identifier value of HARDWARE\\DESCRIPTION\\System\\MultifunctionAdapter\\0.
It gets "PCI BIOS", and no NT 3.1 network INF lists that platform: the in-box
adapter list is empty and a vendor disk ends in "Setup cannot find OEMSETUP.INF or
OEMSETNT.INF".  NT 3.51 and later walk the whole list (STF_BUSTYPELIST), so for
them only the presence of the entries matters, not their order.

What: two code sequences in the detector's HardwareDetection routine are replaced
in place (no bytes are added, nothing else moves):

  0x16CE  the ISA/EISA adapter is linked as the first child of the root instead of
          being appended to the adapter chain (86 bytes);
  0x1EAA  the ACPI BIOS adapter is inserted behind the ISA adapter instead of
          overwriting the ISA adapter's sibling pointer (46 bytes).

The result is "ISA", "ACPI BIOS", "PCI BIOS", "PCI", "APM": every entry is still
there with its data and children, the old bus type just comes first.

Checked in QEMU with the patched file: Windows NT 3.1 (1 GB; Network Setup lists
the in-box adapters and accepts a vendor OEMSETUP.INF), Windows NT 4.0 and
Windows XP SP3 (ACPI HAL) boot and run as before.

The tool only accepts the exact file it was written for and never writes over its
input.  It works on the user's own copy; no Microsoft code ships with RetroExtender.
"""
import hashlib
import sys

SHA_IN = "17ed3744ff8cb847ef89d0e42111e6ba27bd688b160a594a3abef078e05c4868"
SHA_OUT = "192df846f5549f23e83d8e4fb7bce8c233eaf0f83fe7b772975cf0938c3e29ba"
SITES = (
    (0x16CE,
     "837ee6017403e92a00c45e9aa164118b166611268947082689570ac45e9a268b07268b5702c41e641126890726895702e92300c45e9aa164118b16661126894704268957068b469a8b569cc41e641126890726895702",
     "c49e6cfe26668b4704668b1664112666895704668b966cfec41e6411266689172666894708eb2f9090909090909090909090909090909090909090909090909090909090909090909090909090909090909090909090"),
    (0x1EAA,
     "c45e9a26c41f8b8676ff8b9678ff268947082689570ac45e9a26c41f268b07268b5702c49e76ff26890726895702",
     "c45e9a26c41f26668b4708668b9676ff266689570826668b17c49e76ff266689172666894708eb06909090909090"),
)


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    d = bytearray(open(sys.argv[1], "rb").read())
    h = hashlib.sha256(d).hexdigest()
    if h == SHA_OUT:
        print("already patched")
        return 0
    if h != SHA_IN:
        print("not the Windows Server 2003 SP2 NTDETECT.COM this patch was made for (sha256 %s)" % h)
        return 1
    for off, old, new in SITES:
        old = bytes.fromhex(old)
        new = bytes.fromhex(new)
        if bytes(d[off:off + len(old)]) != old or len(old) != len(new):
            print("unexpected bytes at 0x%X" % off)
            return 1
        d[off:off + len(new)] = new
    if hashlib.sha256(d).hexdigest() != SHA_OUT:
        print("internal error: wrong result")
        return 1
    if sys.argv[2] == sys.argv[1]:
        print("refusing to write over the input")
        return 1
    open(sys.argv[2], "wb").write(d)
    print("written %s: ISA is now the first adapter" % sys.argv[2])
    return 0


if __name__ == "__main__":
    sys.exit(main())
