# Module contracts and change isolation

## Dependency direction

Product adapters (DSS / XTypes, planned) -> typed codecs -> CdrBuffer public primitives.
CdrSizeCalculator is a parallel, independent size-calculation implementation; wire-size parity is a cross-module contract.
No dependency on product type models in the CDR core. Keep the existing OBJECT target and C++17 public API. Do not introduce runtime DLL/SO dependencies.

| Responsibility | Implementation | Contract / tests |
| --- | --- | --- |
| Owned buffer lifecycle | CdrBufferStorage.cpp | reserve/load/reset/release, sample reset, live self-range validation; cdr_storage |
| Cursor, endian, alignment, guard/transactions | CdrBuffer.cpp | checked cursor and rollback, no codec/type-model dependency; cdr_buffer, cdr_stability |
| Wire headers | Xcdr1Codec.cpp, Xcdr2Codec.cpp, Encapsulation.cpp | version-specific wire bytes, bounds; cdr_buffer, cdr_special |
| Primitive values | ValueCodec.cpp | values, bulk paths, staged results; cdr_value, cdr_special |
| Aggregate / collection | AggregateCodec.cpp, CollectionCodec.cpp | scoped member boundaries, callbacks, count/presence; cdr_aggregate, cdr_collection |
| Size | CdrSizeCalculator.cpp | size equals emitted bytes; cdr_size |
| Cross-module | integration, fuzz and benchmarks | cdr_fuzz, cdr_stability, benchmark targets |

## Change rules

- Changes to storage allocation/reuse must not modify wire codecs. Keep existing public signatures stable; add narrowly scoped APIs and explicit lifetime contracts when required.
- Owned load copies; a future borrowed read view must be separate and explicitly read-only. Do not silently change ownership.
- A retained buffer may hold up to its previous peak capacity. Caller can release owned byte storage when done; this is not secure erasure.
- Buffer pointers and iterators are not stable across mutation; no external concurrent mutation or use across reset.
- Per-module contract tests are useful for quick iteration. Full CI, sanitizer and cross-module tests remain required before accepting a change; passing module tests is not a license to skip regression testing.
- Keep structural refactoring separate from performance and normative fixes. Review the diff, verify dependencies and compare identical workloads before claiming speedups.
- A future change to public CdrBuffer layout requires internal consumer rebuild; preserve existing product-facing ABI via adapters/PIMPL.

## Remaining work

Separate no-copy reader input ownership from wire rule implementations; establish a reader input abstraction first. Add direct adapters, module-specific independent wire vectors, dependency checks and matched end-to-end performance gates. Existing codecs are not yet certified or frozen.
