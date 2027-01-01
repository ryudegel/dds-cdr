# SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
# SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
# See LICENSE for personal study rights and restrictions on use and distribution.
"""Independent small CDR fixtures; run with output directory argument."""
import pathlib, struct, sys
out = pathlib.Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)
for v in (0,1):
    for be in (0,1):
        def w(x): return struct.pack(('>' if be else '<')+'I',x)
        def h(x): return struct.pack(('>' if be else '<')+'H',x)
        def d(x): return w(len(x))+x if v else x
        def m(i,x): return w((2<<28)|i)+x if v else h(i)+h(len(x))+x
        def agg(x): return d(x) if v else x+h(0x7f02)+h(0)
        flags=v+2*be
        s=w(2)+b'A\0'; wide=w(2)+h(65)
        member=m(1,w(7)); disc=m(0,w(3))
        cases={0:s,1:wide,2:w(3)+b'abc',3:b'\1',4:w(0x20000001)+w(7),5:h(1)+h(4)+w(7),6:w(4)+w(7),7:agg(member),8:agg(disc+member),9:d(w(1)+w(7)),10:(b'\1\0\0\0'+w(7) if v else member),11:bytes([0,(6 if v else 0)+(0 if be else 1),0,0]),12:d((b'' if v else w(1))+w(7)+s),13:b'\x01',14:b'\x01',15:w(3)+b'abc'}
        cases.update({16:w(3)+b'\xffA\0',17:bytes(range(16)),18:agg(member)})
        for op, data in cases.items():
            (out/f'{flags}-{op}').write_bytes(bytes([op,flags])+data)
            for mode in (32,64,128,160,192):
                (out/f'{flags}-{op}-{mode}').write_bytes(bytes([op,flags|mode])+data)
        # Nonzero Float128 counts, exact and truncated wire ranges.
        for count in (1,2,8):
            payload=bytes(range(16))*count
            for size in (len(payload),len(payload)-1):
                (out/f'{flags}-float128-{count}-{size}').write_bytes(bytes([17,flags|(count<<3)])+payload[:size])
        # Exercise the maximum harness payload on entry (not only mutations).
        (out/f'{flags}-max-payload').write_bytes(bytes([2,flags|128])+w(4096)+b'A'*4092)
        # A successful first string consumes bytes, then missing/invalid second
        # map value forces aggregate rollback; include malformed Unicode too.
        for op,payload in [(0,w(3)+b'\xc0\x80\0'),(1,w(2)+h(0xd800)),(12,d((b'' if v else w(2))+w(7)+s+b'\0\0'+w(7)+w(3)+b'xx'))]:
            (out/f'{flags}-budget-{op}').write_bytes(bytes([op,flags])+payload)
        if v:
            (out/f'{flags}-counted-map').write_bytes(bytes([12,flags|16])+d(w(1)+w(7)+s))
        else:
            (out/f'{flags}-legacy').write_bytes(bytes([7,flags|12])+h(0xc001)+h(4)+w(7)+h(0x3f02)+h(0))
