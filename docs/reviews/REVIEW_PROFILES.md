# Independent review profiles

Owner preference (2026-12-04): prepare two distinct review packages and copy-ready Korean prompts for each future pinned source SHA. Both reviewers must see byte-identical production source and must review independently, without the other reviewer's conclusions.

| Profile | Package | Request |
|---|---|---|
| Gemini | include/, src/, tests/, CMakeLists.txt, relevant architecture/conformance notes, CI evidence and benchmark CSV | Detailed normative review, build/test where possible, golden wire, fuzz, vendor interop and performance |
| Claude (free quota) | include/ and src/ only, plus a short review prompt; no tests, benchmark CSV, CI logs, build files or long documentation | Static code review, OMG standard conformance, memory safety and transactional correctness; prioritize P0/P1, at most five key findings; no build/test/benchmark execution requested |

Claude may mark tests and exact standard references unverified; Gemini and internal CI provide execution evidence. This is an explicit difference in review scope, not a waiver of independent review, release blockers, or product-level validation. If a subsequent Claude review needs more context, provide only narrowly relevant code on owner approval. Use separate private curated snapshots, verify original blob SHAs, do not include .git history, credentials, previous review conclusions or actual operational data. No upload, reviewer invitation, external transmission or public publication by the assistant.

Current source: a63ef2346fe0d774dcf7bf5a6c9da665b7915463
Gemini full package: 55ebe662af2f3a68b6aa51e250565e71f6fac357
Claude source-only package: 98756e46bab0555c8adbd595e62b74177e8ee87a
