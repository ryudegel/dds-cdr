# Decode and build contracts — phase-1 local baseline

Baseline b570d44. This document clarifies existing behavior; it does not change API, ABI, wire format, or default validation.

## Input trust
- Basic is the default and requires caller-guaranteed valid UTF-8/UTF-16. It retains structural and resource safety checks, not Unicode scalar validation.
- Untrusted network consumers must select Strict while idle, check the return value, and fail closed if selection or decode fails. Reused buffers retain policy across reset/load/borrow; enforce at the receive boundary, not only on first construction.
- XCDR1 raw_string is explicitly non-Unicode legacy octet compatibility (terminator/bounds enforced). Strict does not turn this API into a Unicode validator. Do not use it to bypass untrusted Unicode validation; schema and legacy profile must explicitly authorize it. XCDR2 rejects raw_string.
- Actual DSS/SMART DDS/UMAA adapter enforcement must be tested with malformed inputs on new and reused buffers before product use.

## Transaction and publication
ReadTransaction snapshots stream state (cursor, origin, read limits, decode budgets and guard state as defined by implementation), not arbitrary caller-owned objects. A successful inner read can publish a new value even if a later member fails and the outer transaction restores stream state. This applies to scalar, bool, enum, bitmask, float128, string/wstring, primitive array/sequence and callback-based decode outputs. Do not assume a group of successful individual reads is atomic. Individual failure guarantees are API-specific; callbacks must obey their own staging contract.

For compound atomic publication use top-level decode_atomic or decode_atomic_with_staging with independent owning objects, noexcept swap, nonaliasing storage and no external side effects. Decoder initializes the complete logical value. On failure destination is preserved; reusable staging may be modified. On success staging receives old destination. These APIs cannot be nested inside an active read transaction. See existing CdrBuffer.h contract and evidence/claude-final/20261205/originals.tar.xz actual probe. String capacity reuse performs potentially throwing assign/resize before commit to retain rollback; validated subsequent operations and guard invariants make commit successful. Preserve that invariant when changing commit conditions.

## Build consistency
detail/UnicodeValidation.h is an internal inline implementation. Build every translation unit that includes it with the same SIMD feature macros and target settings within a linked program. Do not mix SSE2 and forced-portable definitions of the same inline functions. Use separate build trees for portability testing; existing x86 Clang -U__SSE2__ builds test fallback, not native ARM64 or BE. Do not include detail headers from normal consumer code. If future per-function dispatch or per-TU variants are needed, isolate distinct symbols/definitions and rerun ODR/ABI/functional checks. No claim of verified mixed-feature linking.
