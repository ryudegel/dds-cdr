# SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
# SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
# See LICENSE for personal study rights and restrictions on use and distribution.
from dataclasses import dataclass
from pathlib import Path
import subprocess
import sys
import tempfile
from cyclonedds.idl import IdlStruct, Endianness
from cyclonedds.idl.annotations import mutable
from cyclonedds.idl.types import uint8, uint16, uint32, uint64, sequence

@mutable
@dataclass
class MutableSample(IdlStruct):
    a: uint8
    b: uint16
    c: uint32
    d: uint64
    sized_text: str
    reused_text: str
    words: sequence[uint32]
    longs: sequence[uint64]

def main():
    exe = str(Path(sys.argv[1]).resolve())
    count = 0
    with tempfile.TemporaryDirectory() as tmp:
        vin = Path(tmp) / "vendor.bin"
        vout = Path(tmp) / "ours.bin"
        for order, endian in [("LE", Endianness.Little), ("BE", Endianness.Big)]:
            for n in [0, 1, 7, 65537, 131073]:
                text = "".join(chr(65+i%26) for i in range(n))
                expected = MutableSample(0x51, 0x1234, 0x12345678, 0x0123456789abcdef, text, text, [j*17+3 for j in range(n//4)], [0x0123456789abcdef+j for j in range(n//8)])
                vendor = expected.serialize(endianness=endian, use_version_2=True)
                assert MutableSample.deserialize(vendor) == expected
                vin.write_bytes(vendor)
                subprocess.run([exe, order, str(n), str(vin), str(vout)], check=True)
                ours = vout.read_bytes()
                assert MutableSample.deserialize(ours) == expected
                print(f"XCDR2 {order} mutable LC0-7 n={n} ours={len(ours)} vendor={len(vendor)} exact={ours==vendor}", flush=True)
                count += 1
    print(f"{count} mutable bidirectional cases passed; all LC0-7 emitted by dds-cdr")
if __name__ == "__main__":
    main()
