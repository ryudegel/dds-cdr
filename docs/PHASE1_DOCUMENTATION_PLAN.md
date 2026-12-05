# Phase 1 post-development documentation plan

Owner request, 2026-12-05. Status: PENDING, not yet started.

## Timing and scope
First finish dds-cdr as an independent OMG standards-based C++17 CDR core. SMART DDS engine replacement is a long-term use case, not a phase-1 module completion prerequisite. Continue existing stabilization, performance decisions, feasible regression tests and independent review. Record environment-blocked tests separately; do not defer known correctness/safety defects. Once the phase-1 module development is judged complete under REVIEW_GATE.md, pin the validated candidate and begin the source annotation and manual work below. Do not prematurely annotate unstable implementation or write a manual describing unimplemented behavior. Documentation is a distinct post-development delivery step, before handing over the documented phase-1 baseline.

## Source annotations
- Cover every project-owned core function in include/ and src/, including public API, templates, internal helpers, constructors/destructors, overloads and callbacks. Explain purpose, responsibilities, parameter types/units/direction, return values, prerequisites, postconditions, failure/exception/rollback behavior, ownership/lifetime/aliasing, threading restrictions, and usage where applicable.
- Add detailed Korean line-level comments to implementation statements and meaningful operations, including branches, loops, bit masks, alignment and padding, arithmetic bounds checks, cursor updates, allocation/copy optimizations, endian conversion and transaction/budget handling. Explain why and the applicable invariant; avoid merely restating syntax. Retain exact identifiers and English OMG technical terms. Annotate relevant standard clauses with verified references; distinguish normative rules, optional compatibility policies and implementation choices.
- Explain representative tests, fuzz harnesses and benchmarks sufficiently to reproduce their intent; do not modify third-party/generated files or historical evidence merely to annotate them.
- Use consistent Doxygen-compatible function comments (brief, param, return, pre/post, throws, note, warning, see/example as appropriate); maintain portable UTF-8 source encoding and verify Windows compiler encoding requirements rather than silently changing compiler flags.
- Keep documentation changes separate from functional changes. Preserve signatures, ABI, layout, wire bytes, behavior and optimizations. Review diffs for accidental code/preprocessor changes (including macros and line continuations). Rebuild and run feasible full Release and ASan/UBSan regressions after annotation, record exact SHA and any unavailable checks. No blanket binary-identical claim.

## Manual deliverables (planned)
Korean developer/user manual in docs/manual/ with a navigable Markdown index (offline-readable); printable PDF may also be produced from the same content for distribution. This is a planned format choice, not yet an artifact.
1. Architecture, dependencies, file/class responsibilities and supported standard/feature matrix.
2. Windows/Linux C++17 offline build, linking, configuration and examples of consuming the OBJECT target; distinguish tested vs untested environments.
3. Complete public API reference by module/function, parameter/return/error contract and runnable examples; cross-reference annotated code. Cover Buffer/Storage, Value/Collection/Aggregate/Union, XCDR1/2, Encapsulation, SizeCalculator, transactions, staging, budgets and compatibility options as actually implemented at pinned SHA.
4. End-to-end serialization/deserialization examples (both versions/orders, FINAL/APPENDABLE/MUTABLE, optional/union/collections, >64 KiB), size estimation and canonical/peer policy distinctions. Explain caller responsibilities, failure handling and pitfalls.
5. Memory ownership, reuse, performance, resource limits, safety, interoperability profiles, troubleshooting and regression/fuzz/benchmark reproduction.
6. Validation evidence, limitations/deferred register, version/commit traceability, known performance tradeoffs and integration guidance for separately owned consumers. Do not claim SMART DDS/DSS/XTypes product integration or vendor certification not established by tests.

## Completion
Verify all core functions are covered, public examples compile/run where feasible, manual matches annotated source and standards, and no functional regression is introduced. Record documentation coverage, final manual locations, test evidence and documented baseline SHA in DEVELOPMENT_STATUS.md. Do not initiate new GitHub Actions, paid resources or external disclosure. No source annotation, manual or new test is produced by this planning commit.
