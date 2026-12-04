# DDS-XTypes 1.3 wire conformance audit

Reference: [OMG DDS-XTypes 1.3, formal/2020-02-04](https://www.omg.org/spec/DDS-XTypes/1.3/PDF), principally clauses 7.4.1, 7.4.3.4–5 and 7.6.3.1.2. Scope: standalone CDR engine, not DDS/DSS adapters, IDL type selection, a vendor interoperability certification, or XTypes type assignability.

| Rule / clause | Implementation and checked evidence | Scope or follow-up |
| --- | --- | --- |
| (1), 7.4.3.4, 7.6.3.1.2: encapsulation and options | Encapsulation.cpp; cdr_special, cdr_buffer, cdr_borrowed_input. ID spaces, payload origin, version, test padding. | Corrected swapped XCDR Table 39 PL/DELIMITED IDs; RTPS Table 60 mapping is unchanged; reserved option-bit policy is strict, and needs vendor captures. |
| (2), 7.4.1.1.1: primitives | CdrBuffer.cpp; cdr_buffer and cdr_special include alignment/endian bytes and binary128. XCDR1/2 cap alignment at 8/4. | Both wire byte orders are tested on ordinary CI CPUs, not native BE hardware. |
| (3)–(4), 7.4.1.1.2: strings | ValueCodec.cpp; cdr_value. Narrow lengths count bytes including NUL, wide lengths count bytes excluding NUL/BOM. | Unicode validity and IDL-level bound semantics beyond byte/code-unit checks are not certified. |
| (5), Table 32: enum | ValueCodec.cpp; cdr_special. Signed width buckets. | Mapping declared literals, defaults and version/vendor-specific compatibility is adapter policy, not tested here. |
| (6), Table 33: bitmask | ValueCodec.cpp; cdr_special. Unsigned 1/2/4/8 byte buckets, ignore unspecified high wire bits on read, preserve API write bounds. | Boundary, nonzero unused bits and rollback checked in both versions and byte orders. |
| (7): alias | ValueCodec.cpp; cdr_special. Delegates to base codec. | Correct base-type selection belongs to adapter. |
| (8)–(13): arrays/sequences | CollectionCodec.cpp, ValueCodec.cpp; cdr_collection, cdr_value, cdr_size and cdr_decode_budget. Primitive count/payload and composite XCDR2 DHEADER paths. | Adapter must classify alias/enum/bitmask correctly; do not infer primitive status from byte width. |
| (14)–(16): maps | CollectionCodec.cpp and cdr_collection. Primitive and XCDR1 use count; XCDR2 non-primitive follows literal 1.3 Rule 15 without count. | [DDSXTY14-72](https://issues.omg.org/issues/DDSXTY14-72) identifies the missing count; 1.4 beta adds it. Do not silently change 1.3 wire format; choose and test a vendor-compatible profile before adapters. |
| (17)–(20), 7.4.3.5.2: final and optional | AggregateCodec.cpp; cdr_aggregate. XCDR1 member header/size/origin, XCDR2 Boolean; mutable omission delegated to caller. | Inheritance ordering and schema evolution require adapter tests. |
| (21)–(22), 7.4.3.5.1: XCDR2 mutable and EMHEADER | Xcdr2Codec.cpp, AggregateCodec.cpp; cdr_buffer covers LC0–7, cdr_aggregate covers member scope. Aggregate writer uses LC4; lower-level API permits LC5–7. | Vendor wire optimization choices not tested. |
| (23)–(25), 7.4.1.2: XCDR1 mutable and short/long PL | Xcdr1Codec.cpp, AggregateCodec.cpp; cdr_buffer, cdr_aggregate. Exact length before padding, relative member origin, sentinel, extended flags. | Unknown non-MU implementation-specific / short reserved PIDs skip with budget (F05, cdr_xcdr1_extensions); actual vendor capture pending. Discovery PID=1 and unspecified extended flags remain unsupported. |
| (26)–(28): final and mutable unions | AggregateCodec.cpp, MutableUnionReader.cpp; cdr_mutable_union includes independent canonical byte vectors for XCDR1/2 LE/BE, reordered members, no branch and MU policy. | External callback state and schema/discriminator semantics are caller-owned. |
| (29)–(30): appendable | AggregateCodec.cpp; cdr_aggregate. XCDR1 body as final, XCDR2 bounded DHEADER with trailing bytes skipped on decode. | Missing reader-side fields, nested evolution and actual type plans require adapter integration validation. |
| Cross-check: encoded size | CdrSizeCalculator.cpp, cdr_size, cdr_special and cdr_buffer. | Size parity on covered cases is not an independent wire oracle or full schema traversal. |

Existing golden vectors and regression tests are useful wire evidence, not proof of general conformance. Vendor captures (both directions), native BE execution, and actual >64 KiB UMAA samples are explicitly open. Keep those independent of this module-level audit.
