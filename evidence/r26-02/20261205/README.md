# R26-02 mixed UTF16 validation

## 2026-12-05: R26-02 UTF16 mixed SSE2 optimization and R26-07 oracle coverage

Base 16e72ed92d72700484327409b06791cc6bfc298f; 71/71 standalone source/build/test file Git blobs matched remote, candidate 72 files. Only UnicodeValidation.h (3979eadccd23836aa67dcdbdf276437161851f12), CMakeLists.txt (f13f70d6af9008afd55491fd95f6e85b46c7ffc0) and new tests/test_utf16_scalar.cpp (4f0e2b1c0540f358758990673ee338ffadaf287e) changed. R26-02 is verified performance limitation, not an earlier encoding correctness defect. Adopt independent implementation with original surrogate-free prefix fast path plus mixed SSE2 lane-mask carry (two movemask bits per 16-bit lane), wire-order masks for LE/BE, exact scalar tail and unchanged markers/Basic/portable semantics. No new dependency/public API/layout or wire change. Reject blind replacement with reviewer all-block byte-swapping loop: preserve Korean/English prefix and avoid needless swapping; reviewer proposal not independently timed, no claim it fails. 
R26-07 partial: new independent scalar codepoint oracle, all scalar-code range encoded singly and with prefix lane chosen by cp modulo 8 (not every scalar in all eight positions), targeted boundary combinations, 0..15 wire offsets, exact-size allocations, marker cases and 200k seeded random cases. 2,635,445 cases x6 (native/LE/BE each Basic/Strict) =15,812,670 comparisons per configuration, Clang Release/ASan+UBSan SSE2 and forced portable, 63,250,680 comparisons total, all pass. Full GCC14.2 Release 40/40 16.72s, Clang17 ASan+UBSan 40/40 45.60s, Clang Release -U__SSE2__ 40/40 16.16s; JUnit 0 failures/skipped/disabled. No new libFuzzer campaign yet.
Matched same GCC O3 fixture 384 conditions x7 alternating rounds x2 revisions =5376 batch means, CPU0, XCDR1/2 LE/BE Basic/Strict, 128B/64KiB/1MiB/10MiB, 4 patterns, reused write/fresh destination read/reused read, default budgets reset by borrow/load; golden/roundtrip checked before/after timed batches. Ratios of per-condition median then group median, >=64KiB strict (write/fresh read/reused read): BMP .979873/1.006557/.997146; leading pair .314416/.313843/.288494; periodic boundary pair .326824/.297608/.276945; dense .425204/.371801/.339527. Basic large group medians .998522–1.003783, individual Basic worst 1.166826, strict BMP individual worst 1.082607; no universal nonregression. This is not actual product end-to-end. R26-02 fixed/locally verified pending rereview. R26-07 partial, load fault tests previously done, oracle now added, fuzz budget/reuse/API and map overflow fault tests remain. 
Exact benchmark source blob bee8c9171081f1a4afdfd7892775a1f122f6a48a; exact oracle original archive blob 2b387d99ca9be7491ac18633ad29178f0bf4da0e SHA256 b655c9af4cc6a1a79d00eb94f39c2d78cda07e02aea16955be92fa47b7660a82; original raw CSV/build/CTest/JUnit hashes in evidence/r26-02/20261205/RAW_SHA256SUMS.txt. Verified complete user backup dds-cdr-r26-02-validation.zip (186 entries, 327484 bytes, SHA256 d66fd2f5129f240a42d20537ea60b4bd4fc9a3f11668067381e389414c378e68) contains both source snapshots, exact 14 CSVs, full build/CTest/JUnit/oracle/driver logs, scripts, manifests and derived ratios. Raw CSVs and full logs/JUnit not fully transferred to remote due to connector binary transfer limits; keep user backup and earlier pending archival items. No Actions, vendor/Windows/ARM/native BE still deferred. NEXT R26-03: separately benchmark width-2 endian SWAR and C++17 safe UTF16 growth/no-zero-init alternatives, reject direct typed pointer into wire or LE-only swapped tail, preserve rollback; then R26-05/06/07/08 and final regression/fuzz/rereview. No final phase-1 freeze/manual yet.

## Reproduction
Use exact base/ and candidate/ snapshots from backup, evidence/ scripts. On Linux x86_64:
```bash
bash evidence/run-oracle.sh
bash evidence/run-full.sh release
bash evidence/run-full.sh san
bash evidence/run-portable.sh
bash evidence/run-bench.sh
python evidence/analyze.py
```
Run benchmark alone (no competing builds) and pin CPU0 where available; timing includes buffer reset/bind, codec, fresh-output clearing, not fixture generation. 3 or more repetitions/batch. Basic validation does not use SIMD body. Native BE and ARM are not verified by -U__SSE2__.
To reproduce benchmark from this directory with exact base and candidate checkouts in sibling working paths, use the following commands (same original flags and alternating order):
```bash
for rev in base candidate; do
 g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror -I"$rev/include" evidence/bench-utf16.cpp "$rev"/src/*.cpp -o "bench-$rev"
done
for r in {1..7}; do
 if ((r%2)); then order=(base candidate); else order=(candidate base); fi
 for rev in "${order[@]}"; do taskset -c 0 "./bench-$rev" > "evidence/$rev-$r.csv"; done
done
```
