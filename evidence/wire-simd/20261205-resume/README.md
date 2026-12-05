# Wire UTF-16 focused re-verification (2026-12-05)

Source identity: main at 1ccba3d5b2a6e825a6f60e53f6dd3411b942c0f8; six changed production/test blobs equal source checkpoint d12a164d0ad166a20fb48860c6873de13b27e5fe.
Actual local files: include/dds/cdr/detail/UnicodeValidation.h blob 4bb5f01debead1074aa3afa1aecdfa215d0f8b4f; evidence/wire-simd/oracle.cpp blob 1363610df8d1655db0392ed73722b462b377dc81. Restored from connector text and confirmed by git hash-object. Header-only validator tests, not ValueCodec/CDR framing tests. Linux x86_64, Clang 17.0.0. Default SSE2 and forced portable C++ branch (-U__SSE2__, not an ARM64/BE-host or pre-SSE2 hardware test). Wire LE/BE tested independently. No production changes; retain candidate pending full regression.

## Results

| Configuration | Existing scalar differential | Independent state-machine probe |
|---|---:|---:|
| SSE2 optimized O2 | 1,000,000 PASS | 18,127,200 PASS |
| SSE2 O1 ASan+UBSan | 1,000,000 PASS | 18,127,200 PASS |
| Portable optimized O2 | 1,000,000 PASS | 18,127,200 PASS |
| Portable O1 ASan+UBSan | 1,000,000 PASS | 18,127,200 PASS |

Each new probe checks 3,021,200 input fixtures across six host/wire/policy checks. All 65,536 code units individually and at boundary positions, all 1,048,576 valid surrogate pairs across the 8-unit SIMD boundary, selected malformed combinations and offsets 0–15, deterministic random lengths/content. Basic marker policy and Strict pairing checked separately; probe intentionally implements existing policy, not independent OMG interpretation. Explicit abort checks remain active under NDEBUG. Four builds repeat the same fixtures; not 72 million unique inputs. No sanitizer findings in these runs. No performance measurements, no independent external review.

## Reproduce from repository root

```bash
set -e
for mode in sse2 portable; do
  flags=()
  if [ "$mode" = portable ]; then flags=(-U__SSE2__); fi
  for src in evidence/wire-simd/oracle.cpp evidence/wire-simd/20261205-resume/wire_boundary.cpp; do
    clang++ -std=c++17 -O2 -DNDEBUG -Wall -Wextra -Werror "${flags[@]}" -Iinclude "$src" -o /tmp/cdr-wire-test
    /tmp/cdr-wire-test
    clang++ -std=c++17 -O1 -g -DNDEBUG -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer "${flags[@]}" -Iinclude "$src" -o /tmp/cdr-wire-test-san
    /tmp/cdr-wire-test-san
  done
done
```

Original oracle log was compiled without -DNDEBUG; its checks are explicit return values. Exact executed commands in the logs.

## Raw evidence SHA256 (local originals, same remote Git blobs)

- wire_boundary.cpp: 3e0254fdd6ac701ca966a651b0311441d09ca95e83647490568b815fa3883ff6 (blob f008de88b179f1e4c43cd4a4385708a9a14ff04d)
- oracle-run.log: 4caee21bb2abfec33e70121e8b06aa6fadd9512b000558502c52ae437bbea525 (blob 81249ee22342d077197ec98eadc8222a2dd80388)
- boundary-run.log: 3d77b82346532083c8c2476579fa7d58fb35e4b2bef06c292e5ae3d2517142d4 (blob 4192496afab6eae045e75f226be5c4629e36e20e)
- Source header: ff6ba08d32b90268238fb42315b50dcf56f65f09179f02aacd934eed37524ce4
- Original oracle: 53281f0dd13d7d1d8ae5ed16450edd8515ca56e15a166bb5383cd1fa9c6208df

## Blockers and NEXT

git ls-remote failed with Could not resolve host: github.com. Library backup files (Wire SIMD candidate, integrated SSE2 candidate, combined backup, new-chat handover and e657c24 validation) were found, but raw-file materialization denied (no authorized raw-byte materialization path). Historical bulk evidence still pending. Full current tree not locally restored. CMakeLists.txt static inspection: DDS_CDR_BUILD_TESTS defaults OFF, ON registers 38 tests (34 functional, 4 benchmark); separate Fast-CDR target optional. Do not treat an empty CTest run as success. Full assert audit and full Release/ASan+UBSan execution remain unverified. After obtaining exact full checkout, run:

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DDDS_CDR_BUILD_TESTS=ON
cmake --build build-release --parallel
ctest --test-dir build-release -N
ctest --test-dir build-release --no-tests=error --output-on-failure
cmake -S . -B build-san -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_COMPILER=clang++ -DDDS_CDR_BUILD_TESTS=ON -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-san --parallel
ctest --test-dir build-san -N
ctest --test-dir build-san --no-tests=error --output-on-failure
```

Require exactly 38 registered and executed tests per build (at this source baseline), zero failures/skips, inspect check/assert activation independently, save actual full logs. Then measure matched parent/candidate full codec performance and continue HANDOVER NEXT. No Actions, no new external disclosure. No release acceptance.
