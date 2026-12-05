# Linux diagnostic ABI swap and dual-policy core fuzz
Production baseline e657c24cf6555353366c0969bf41e0eb3eba75db -> d3c7a25f8e92605dbfe1505561ef101f092c1de1, main 1b9445db8e845be54675d86482f9bbaf56701331. All 22 production blobs on each side and 12 old test blobs matched remote. Only fuzz test source changed in this checkpoint; previous 39/39 full Release/sanitizer result remains tied to unchanged production, not a new full CTest.

## ABI actual experiment
Build separate shared libraries with identical SONAME and diagnostic default symbol visibility. Compile 13 client executables once with old headers and old DSO. Execute each with old DSO, replace active library file with latest DSO and run same binaries with SHA256 rechecked. GCC14.2 O2 and Clang17 O2 ASan+UBSan, both old/new 13/13 each (52 total runs); no sanitizer findings. 12 exact prior functional test sources plus abi-probe.cpp (array of CdrBuffers, 128KiB roundtrip, transactional rollback and malformed UTF8 default). This deliberately exposes C++ core symbols for a diagnostic, unlike intended hidden OBJECT library inside product. Not an actual product ABI or formal standard C++ ABI guarantee.

Clang AST layout comparison selected six records, all pre-existing offsets, sizes and alignment preserved: CdrBuffer 272/8, ReadTransaction 88/8, WriteTransaction 56/8, ScopedOrigin 16/8, CdrSizeCalculator 40/8, Encapsulation 4/1 (size/alignment). StringValidation field offset 194 in prior padding. Initial all-symbol compare rejected because GCC emitted one old detail::valid_utf16_units instantiation no longer present; Clang emitted two old detail::valid_utf16_wire/units signatures no longer present. Retain original failed runs; rerun filters internal detail symbols only. Old diagnostic CDR symbol counts 158 GCC/167 Clang, new 159/169; no removed non-detail CDR symbols. Counts include internal symbols, not public export contract. Old client malformed UTF8 acceptance changes from false to true by default. Intentional Basic default, requires Strict migration where existing product relied on rejection. No claim of unchanged all behavior or live process hot swap.

## Fuzz
tests/fuzz/fuzz_cdr.cpp tested blob a1881d1d5c584748511c9227d32e3e5c48569ee9 SHA256 aeb972e16c404a72e7c876d136e5655677019705c6a373254d49212c6decfed9. Both policies and owned/borrowed paths for each in-range input; existing 16 decoder operations, rollback/bounds/state invariants. Clang17 -fsanitize=fuzzer,address,undefined on harness and all 10 production .cpp. 108 initial corpus files per seed (68 existing plus 40 independent Unicode seeds); max input 4098, string bound 128, not a large-sample or complete coverage campaign. All exit zero:
| Seed | Runs | cov | ft | corpus count | elapsed |
|---|---:|---:|---:|---:|---:|
|20261205|200000|1099|2099|280|1s|
|20261206|200000|1099|2110|273|1s|
|20261207|1000000|1125|2321|349|9s|
|20261208|1000000|1174|2430|365|9s|
|20261209|1000000|1161|2401|338|9s|
No crash, ASan or UBSan findings. Counts are libFuzzer runs (not unique inputs, not all four paths executed for inputs shorter than 2); cov and ft are instrumentation counters, not percent.

## Replay
Extract repro-originals.tar.xz into a clean evidence directory. Place exact e657c24 and candidate source in old/ and new/. Copy current tests/fuzz/fuzz_cdr.cpp to evidence/fuzz_cdr.cpp. From working directory:
```bash
bash evidence/run-abi.sh old new evidence build-release
ASAN_OPTIONS=halt_on_error=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 CXX=clang++ bash evidence/run-abi.sh old new evidence build-san -fsanitize=address,undefined -fno-omit-frame-pointer
for rev in old new; do clang++ -std=c++17 -I"$rev/include" -Xclang -fdump-record-layouts -fsyntax-only evidence/layout.cpp > "evidence/layout-$rev.log" 2>&1; done
bash evidence/environment.sh
bash evidence/run-fuzz-200k.sh new evidence fuzz
bash evidence/run-fuzz.sh new evidence fuzz
```
Use clean corpus/work paths for new runs. Original build logs and scripts inside archive; original failed symbol-check script retained. No Actions.
## Evidence / limits
- abi-logs.tar.xz: original GCC and Clang logs, initial failing logs, removed internal symbols and exit files, SHA256 881c0ad0b094aeb67c98b68c65822972781328ba7edb988b13b7e2ad39aa0dfd, blob aa539166ebaecdf02d65b8467f8b2b0ab8d048da.
- repro-originals.tar.xz: exact ABI probe, layout/environment/reproduction scripts, initial script, fuzz build logs and exit files, SHA256 00fc76bcbbf1011f3a025470ca058e4576407c1e52b47d2055e93bad7f48b9ef, blob aa56d66bfa22817ff4e44039cb54127ceea3863f.
- Fuzz raw log SHA256: 20261205 63057c956f237469c77d4fdd8e70ad458bed41200bef630c1e012be6842080d8; 20261206 47283867a1806b90c33b4493099f8a41a07b3efc2415b16d3e8892fe020e67f8; 20261207 b4a5edc3f2a312af0c2fa3c928f32bb3c2ec87983dae55394324a0916027a51c; 20261208 8cbcdd7e5d6753d36b7eac70898b1d6ff42aeb934800f27a4e4f2cd5d06d2963; 20261209 751522e8fc2942815e339f51843877474a51f17e2c785bc66d9113ddc80df898. Raw logs/corpora not fully transferred to remote. 
- Complete private user backup dds-cdr-abi-fuzz-validation.zip (2320 entries, 980745 bytes, SHA256 4349676ed7d0a5d8b985166f69bdc314191b39079bce2eb6fe3ffd6e5f55d6a9), both snapshots, complete logs/corpora/hash manifests. Full raw fuzz/layout/symbol/environment originals and historical originals remain remote archival pending; no direct container ZIP upload available in connector.
- Independent review ZIP dds-cdr-final-independent-review.zip (74 entries, 128981 bytes, SHA256 b986278841aeec948c1c55b544456a98716b756448ac604b306e32fbf2a4420d), 71 standalone source files including all production, review request and manifests; not entire repo/vendor suite. Review request blob 2e45b425630568e6e8869d1dec9597323b96b2d7.
- SDK environment probe no usable vendor SDK, cross compiler/emulator, Windows, GitHub DNS; actual current vendor tests not executed. Existing historical vendor results do not establish current PASS. See deferred register; actual product ABI/UMAA/DSS and external independent review still pending. No RTI, Actions or external disclosure. Candidate not final approved.
