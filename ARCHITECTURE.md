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
- Owned load copies; borrow_input explicitly binds a read-only external sample without copying. Caller owns its lifetime and must keep it immutable until detach/reset/destruction. bytes() exposes owned storage only (empty in borrowed mode); readers use input_data()/input_size(). Writes, patching and write transactions are disabled while borrowed. Reset/load/release detach the view; external storage is never released by the buffer.
- A retained buffer may hold up to its previous peak capacity. Caller can release owned byte storage when done; this is not secure erasure.
- Buffer pointers and iterators are not stable across mutation; no external concurrent mutation or use across reset.
- Per-module contract tests are useful for quick iteration. Full CI, sanitizer and cross-module tests remain required before accepting a change; passing module tests is not a license to skip regression testing.
- Keep structural refactoring separate from performance and normative fixes. Review the diff, verify dependencies and compare identical workloads before claiming speedups.
- A future change to public CdrBuffer layout requires internal consumer rebuild; preserve existing product-facing ABI via adapters/PIMPL.

## Remaining work

Borrowed input now shares the checked CdrBuffer cursor/codec path via active input accessors. Verify the borrowed-input contract and end-to-end load+decode performance before freezing the interface. Separate reader/writer facades can be added later if warranted without duplicating encoding rules. Add direct adapters, module-specific independent wire vectors, dependency checks and matched end-to-end performance gates. Existing codecs are not yet certified or frozen.

## Storage performance contract

`cdr_storage_benchmark` measures identical encapsulated FINAL fixed-array payloads with fresh owning input, reused owning input, borrowed input, fresh output and reserved/reused output. Both CDR versions and byte orders are covered from 64 B to 64 MiB. Bind/load/reset and codec work are timed; fixture preparation, pre-reserve, object construction/destruction and correctness validation are excluded. Each mode verifies exact decoded data or wire bytes; borrowed pointer identity and retained capacities are checked outside timing. Mode order rotates, three warm-up iterations are excluded, sample count is reported, and P99 is reported only with at least 1000 samples. CI Release runs on both OSes; sanitizer runs functional storage tests instead. Timings are observations, not hard thresholds, and fixed-array fixtures are not actual UMAA or DynamicType API measurements.

## Decode budget policy

`detail/DecodeBudget.h` owns work-budget accounting only. By default callback/member iterations have a one-million-element budget, while primitive sequences and narrow/wide strings charge a separate cumulative byte budget equal to the configured CdrBuffer byte limit. Narrow strings charge their encoded payload including the terminator; wide strings charge encoded bytes. The legacy shared mode retains its historical element-count contract and charges strings against a separate cumulative byte limit equal to the CdrBuffer limit. The old configure_decode_limits(elements,depth) explicitly selects the historical shared element budget. configure_decode_budgets(elements,bytes,depth) explicitly selects independent budgets. Both counters reset on sample rebind/reset and restore on read rollback. Fixed arrays and raw reads retain their existing bounds checks, not sequence budget charging; this is not a universal CPU or allocation quota. Wire bounds and alignment checks remain independent. cdr_decode_budget tests policy and integration; no aggregate, collection or header wire codec change.

## Mutable union reader contract

MutableUnionReader.cpp owns indexed mutable-union decoding, sharing the existing aggregate transaction, XCDR1/XCDR2 header readers and member bounds. One header scan charges each member once, detects duplicate IDs and records ranges; the discriminator and selected branch decode directly under scoped bounds/origin. Eight metadata entries are inline; an optional hash table is allocated only for overflow. Unknown MU members fail; no selected branch is permitted when the selector returns null. Callback side effects remain caller-owned. This change removes the redundant outer read transaction; depth counts still include nested header/codec transactions rather than being a pure schema depth. cdr_mutable_union covers both versions/orders, reversed members, exact budget, no branch, truncation, exception, overflow and unknown MU. Full normative review and performance measurement remain separate.

## Classic CDR and output ownership contract

The CDR engine represents Classic PLAIN_CDR through XCDR1 alignment and Encoding::PLAIN (CDR_BE/LE identifiers 0/1). Header-free data is also supported. Legacy DSS baseline dd626f6 emits CDR_LE with no RTPS trailing pad; its one-byte optional presence and other legacy schema conventions are not equivalent to all normative XCDR1 types. Keep legacy DSS compatibility policy in the adapter, never infer it from the shared CDR_LE identifier. cdr_classic uses hand-authored mixed-field vectors and a 131073-byte octet sequence; it is not a test invoking the legacy DSS executable. The exchange_output API lets an adapter transfer owned vector capacity and return a completed sample via swap without copying bytes. Success discards incoming vector contents, failure leaves both unchanged. Adapter must define output-on-failure semantics and must not expose temporary storage while encoding. No codec change is needed for these storage operations.

## Review and freeze policy

See REVIEW_GATE.md. Independent Gemini and Claude review of a common pinned candidate, findings triage and re-review are mandatory before declaring CDR implementation complete. Verified module interfaces remain stable where feasible; full cross-module CI is still required. Prototype integration is not final acceptance.

## Framing and transaction contract (F01/F09)

The public set_payload_end is idle-only and monotonic within a bound sample. Rebind/reset is required to expand it. read_encapsulation is a sample-start framing operation; it may execute inside a valid read transaction, but not under scoped origin/member limits or write transactions. It validates the active frame length (not backing storage) before advancing cursor/origin and shrinking the boundary for RTPS padding. ReadTransaction snapshots payload_end along with cursor/origin/budget. Header output is caller-owned and must be staged when publication must roll back. No additional read transaction is opened by framing. cdr_frame_boundary tests the contract; compare job independently reproduces F01/F09 at the original review SHA. No change to wire profiles.

## Canonical binary128 values

ValueCodec::Float128 is a canonical MSB-first 16-byte object representation independent of the CPU. Typed scalar/array APIs use the common private ordered bulk path, with reversal only for little-endian wire output/input. Raw primitive arrays and sequences (including width=16) remain host-order; they must not be used with canonical Float128 directly. Typed array operations do not write/read a count prefix. Sequence framing and decode budget for typed collections remain the collection/adapter responsibility. No additional runtime library or buffer layout change.

## XCDR2 nonprimitive map profile

CollectionCodec accepts an explicit Xcdr2MapProfile at each map operation. XTYPES_1_3_PRINTED (legacy overload default) writes DHEADER and pairs without a count. COUNTED writes DHEADER, UInt32 count, then pairs (DDSXTY14-72 correction / Fast-CDR 2.3.2 reported wire layout). All other collections are unchanged. The adapter must select one profile consistently for write/read/size calculation, including nested maps; there is no reliable automatic distinction in the wire. For counted maps, size calculation uses dheader(), scalar(4), then member size operations. Golden vectors do not substitute for actual vendor exchange. No global configuration or additional buffer state.

## String validation policy

Standard ValueCodec uses isolated detail/UnicodeValidation.h, checks UTF-8/UTF-16 scalar encoding before committing. Narrow strings retain required terminator and reject embedded NUL. Wide strings have byte length without terminator or BOM; strict policy rejects leading FEFF/FFFE and trailing NUL, while interior FEFF and NUL are data. This conservatively resolves the ambiguity between marker and character at the ends; no normalization or blanket noncharacter ban. Narrow byte and wide code-unit bounds unchanged. Adapter must determine legacy DSS code-page compatibility and IDL-level bound semantics. Validation adds a linear scan; measure actual string workloads before claiming no regression.

## Mutable structure member tracking

AggregateCodec uses private detail/MutableMemberTracker to consolidate duplicate detection and handled-member status. The first 32 distinct IDs are inline; overflow is hashed. Required membership is checked against handled status after full scan, preserving duplicate required IDs. No tracker allocation in the inline case; callbacks and other guards may allocate. No public API, layout or wire format changes. Union's range index is unchanged because it has a different responsibility.

## Sequence publication and capacity reuse

ValueCodec preflights the complete aligned primitive sequence range, aliasing and budget. If destination capacity suffices, commit the local read transaction before the no-allocation uint8_t resize and no-fail shared bulk copy. Growth remains staged; native growth uses a range constructor. Failed validation/allocation leaves destination unchanged. An outer transaction cannot undo successful publication, so adapters requiring atomic whole-sample publication must stage externally. No direct writes into unconstructed vector capacity.

## Bulk array growth

The common ordered array writer preflights complete size and aliasing. Native padded writes reserve before modification and append live bytes. Large swapped writes reserve once and convert in 4 KiB stack chunks, then append; small swaps retain direct resize/swap. This avoids full payload zero initialization on the selected paths, without writing outside vector size. The 16 KiB threshold is an initial benchmark candidate, not a fixed platform-independent optimum. Existing public APIs, object layouts and wire formats remain unchanged.

Small padded native growth below 16 KiB retains direct resize/copy. The large conversion scratch frame is isolated in an out-of-line private helper; this is a measured-regression follow-up candidate, not a guaranteed performance improvement. Reserved native padded writes retain direct append.

## Transaction versus schema depth

max_depth remains an independent cap on active read/write transactions and read-limit scopes. It is not a schema-depth metric. Aggregate and collection readers parse their internal DHEADER using a private nontransactional helper under their existing transaction, so simple nested APPENDABLE and nonprimitive sequence depth matches the writer. Standalone public read_delimited retains its own transaction. Member header, optional and top-level atomic staging operations can still consume additional work depth. Adapter schema recursion limits must be enforced separately, with sufficient internal transaction headroom.

## Test-only vendor interoperability

DDS_CDR_BUILD_FASTCDR_INTEROP defaults OFF. When enabled, an exact Fast-CDR 2.3.2 package is required only for test_fastcdr_interop. The separate workflow builds a pinned static vendor library on Linux and Windows and verifies raw map bytes, exact consumption, and both directions including large samples. The dds_cdr OBJECT library never links Fast-CDR; normal product builds remain offline and dependency-free.

## RTPS options receive policy

Existing inspect/read encapsulation overloads use STRICT. Explicit RtpsOptionsPolicy::IGNORE_UNASSIGNED interprets only second options byte low two bits for RTPS, leaves other bits uninterpreted, preserves padding/frame validation and transaction rollback. XTYPES context remains strict regardless of selection. Writer and finalization remain strict. Adapters select compatibility policy explicitly; actual peer capture validation remains separate.

## Single-pass mutable member

write_mutable_member_sized is an opt-in path for unknown body length. It emits final-width XCDR1 extended PID or XCDR2 LC4 with placeholder length, calls the body once (XCDR1 member-local origin), then patches actual length before commit. No relocation, no preliminary size walk. Existing known-length and compact APIs remain unchanged. Small XCDR1 members pay extended-header overhead; adapters choose by schema. Callback external side effects remain caller responsibility.

## REV-02/03 publication and sized header parity
Validated reused sequences with live size >= requested size retain direct copy; native growth within capacity uses clear + range insert, large swapped growth uses clear + bounded chunk append. No writes into unconstructed vector capacity. All checks and commit precede publication; no allocation on these paths. Small swapped growth retains resize. Benchmark distinguishes fresh (0), live reuse (1) and cleared reuse (2). sized_member_header(id) matches the forced extended XCDR1/LC4 XCDR2 header; XCDR1 body uses ScopedOrigin.

Raw reset_origin is idle-only (otherwise no effect); ScopedOrigin changes/restores the origin directly. Sample-start encapsulation may intentionally transition origin within an outer transaction and rollback restores it. XCDR1 plain header helper now has an explicit RTPS option-policy overload; strict default remains.

## REV-08 collection schema minimum
New CollectionCodec::read overload accepts a conservative min_element_bytes lower bound per element or map pair, excluding inter-element padding. Counted loops reject count > remaining/minimum before budget/callback, and enforce the minimum after each callback. Printed delimited map enforces the per-pair minimum. Zero retains legal zero-byte counted elements, subject to existing work budget. Existing overloads keep compatibility; product adapters must pass a schema-derived minimum (positive when known), and configure appropriate work limits. This is not a blanket CPU quota.

## REV-05 and REV-10
Writer and ID-aware size APIs reject the DynamicData invalid-ID sentinel 0x0fffffff (and larger values); retain other 28-bit IDs including 0x0fffc000..0x0ffffffe because DDSXTY14-8 removed the outdated reserved range. This is an explicit writer API policy, not a claim that the raw 28-bit header field cannot represent the sentinel; reader raw parsing remains unchanged. Schema hash collision/sentinel handling remains adapter-owned. New write_mutable_union_sized uses compact known-length discriminator and sized branch, preserving legacy overload and rollback. XCDR1 extended branch overhead is explicit. No branch prepass.

## REV-09 legacy narrow string policy
Standard UTF-8/UTF-16 APIs remain strict. Explicit write_raw_string/read_raw_string are XCDR1-only octet compatibility helpers, no transcoding or embedded NUL; same bound, terminator, alias, byte budget and rollback checks. Not the XTypes UTF-8 profile; adapters must select by explicit legacy contract, never auto-detect or use for standard DDS traffic. Actual DSS encoding is not yet verified. Narrow read now attempts reuse with assign after full validation and seek; on exception the transaction restores cursor/budget. Growth remains staged. Wide reuse is implemented as described below.

REV-09 wide reuse validates raw UTF-16 wire units before publication into an already-capacious u16string; fresh growth retains original staging. Empty strings commit then clear. No writes into unconstructed storage; resize may initialize new units, so this is allocation reuse rather than a claim of zero-init elimination. Strict UTF policy unchanged.

## 2026-12-05: Consumer-owned adapters and matched performance
Owner explicitly requires adapters in each consumer repository. Three repos verified private. See docs/integration/MODULE_BOUNDARIES.md. DynamicType adapter moved to adapters/dds_cdr (2d55bdc; bea16edda4dfb84d2bf6e1eb0e42f9068dd909a9 records actual layout CTest 1/1 Release and ASan/UBSan); five source/test blobs preserved. Remove seven old adapter files from dds-cdr current main after destination verification, history retained. XTypes adapter path/contract defined at 288463d8b0ebce491c88749008b063d1c00e1680, not implemented yet. Pin local dds-cdr checkout, no reverse dependency, no default consumer build/ABI/SHM change. Existing external disclosure restrictions continue. All prior core code and test source unchanged.
Matched common API performance: 7 alternating rounds x 240 conditions x 2 revisions for each of ba20a73 and f3ab31e comparisons, 6,720 batches total, exact old subset and current hashes, all valid golden/roundtrip checks passed. Evidence evidence/matched-performance-d05af08.md. 64KiB–10MiB seq median vs ba20 0.427/0.409/0.352 latency ratios (fresh write/fresh read/reused read), but mixed/UTF16/ASCII strings slower with added normative validation; f3ab ASCII markedly improved, mixed read 1.112/1.098 median latency ratios. Do not claim overall no regression. Keep CDR-104/106 and mixed UTF8 residual tracked, do not disable strict Unicode. Continue targeted optimization/measurement and independent delta review; modular adapter work may proceed independently. Windows/vendor/actual UMAA/DSS still pending/deferred as appropriate, no new Actions, no final signoff.

## Current module-boundary and policy clarification (2026-12-05)

Earlier descriptions of mandatory strict Unicode validation are superseded by current Basic default / Strict opt-in policy: Basic assumes valid encoding, checks narrow NUL/framing/bounds and wide marker constraints; Strict additionally validates scalar encoding. Raw XCDR1 narrow octet helpers remain explicit legacy paths. Fresh wide reads now validate wire before allocation, and self-append uses validated offsets after resize. No product-specific ABI dependency. A Linux diagnostic OBJECT-to-consumer-SO test at evidence/local-boundary/20261205 verifies hidden core symbols and no separate core DSO dependency, not product integration. See REVIEW_GATE.md for current owner decision: environment-dependent vendor/target tests do not prevent prototype development, but final acceptance remains separate.

## R26-08: explicit framing and schema contracts (2026-12-05)

The four-octet encapsulation API distinguishes RTPS IDs/options from the engine XTYPES non-RTPS framing (Table 39 IDs + zero option bytes). OMG DDS-XTypes 1.3 Table 39's ENC_HEADER alone is two octets, not this full four-octet engine profile. Caller selects context; size calculator includes four octets. Recognized XCDR1 PID_EXTENDED requires slength exactly 8 (section 7.4.1.2.1); unsupported sizes are rejected rather than guessed. MAP primitive classification requires both key and value primitive; adapters derive it from schema; XCDR2 nonprimitive map profile remains explicit (printed 1.3 rule15 vs COUNTED, issue DDSXTY14-72 resolved for 1.4). No wire-policy change. Source: https://www.omg.org/spec/DDS-XTypes/1.3/PDF, pp126–127,134,145,215–216. 
The CMake dds_cdr OBJECT target is consumer-internal, hidden visibility. Diagnostic Linux DSO swap is evidence only; not a supported separately distributed C++ ABI. Future shared-library export requires explicit ABI/API and toolchain/allocator contracts. Public API and layouts unchanged in this checkpoint. See evidence/r26-08/20261205/README.md.
