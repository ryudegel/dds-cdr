# SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
# SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
# See LICENSE for personal study rights and restrictions on use and distribution.
from dataclasses import dataclass
from importlib.metadata import version
from pathlib import Path
import subprocess
import sys
import tempfile
from cyclonedds.idl import IdlStruct, Endianness
from cyclonedds.idl.types import uint32, uint64
from cyclonedds.idl.annotations import final, appendable

@final
@dataclass
class FinalSample(IdlStruct):
    tag: uint32
    stamp: uint64
    text: str

@appendable
@dataclass
class AppendableSample(IdlStruct):
    tag: uint32
    stamp: uint64
    text: str

def main():
    print("Cyclone DDS Python", version("cyclonedds"), flush=True)
    exe = str(Path(sys.argv[1]).resolve())
    count = 0
    with tempfile.TemporaryDirectory() as tmp:
        vendor_file = Path(tmp) / "vendor.bin"
        ours_file = Path(tmp) / "ours.bin"
        for cls, ext in [(FinalSample, "final"), (AppendableSample, "appendable")]:
            for v in [1, 2]:
                for order, endian in [("LE", Endianness.Little), ("BE", Endianness.Big)]:
                    for n in [0, 1, 7, 65537, 131073]:
                        expected = cls(0x12345678, 0x0123456789abcdef, "".join(chr(65+i%26) for i in range(n)))
                        vendor = expected.serialize(endianness=endian, use_version_2=(v == 2))
                        assert cls.deserialize(vendor) == expected
                        vendor_file.write_bytes(vendor)
                        subprocess.run([exe, str(v), order, ext, str(n), str(vendor_file), str(ours_file)], check=True)
                        ours = ours_file.read_bytes()
                        assert cls.deserialize(ours) == expected
                        # Both encoders produce the same schema and encoding.
                        # Byte difference is separate from semantic interop.
                        print(f"XCDR{v} {order} {ext} n={n} ours={len(ours)} vendor={len(vendor)} exact={ours == vendor}", flush=True)
                        count += 1
    print(f"{count} bidirectional semantic cases passed")
if __name__ == "__main__":
    main()
