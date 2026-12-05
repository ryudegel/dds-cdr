# Experimental DynamicType adapter (phase 1)

Target baseline DynamicType dd626f6ca699eb2ee8dffe7ff269cacf1f153063.
This private-repository candidate does not modify DSS ABI, SHM format, key extraction, or existing CDR core.
The caller explicitly declares FINAL; the current registry lacks normative extensibility/member-ID/MU metadata.
Plan requires an already frozen, non-inherited struct, rejects optional/nested/union/enum/unsupported collections.
Supports scalar primitive values, UTF-8 strings, primitive fixed arrays and primitive sequences.
Serialization reads existing raw variants without copying the collection into an intermediate vector.
Deserialization borrows immutable input, stages a new instance and move-publishes only after complete decode.
The current public DSS setters still copy decoded arrays and strings; do not claim zero-copy SHM or a measured speedup.
Scalar float decode rejects setter-induced bit changes. No direct SHM pointer access.
Logical RTPS framing (default) preserves legacy XCDR1 CDR_LE layout for supported data on LE hosts;
optional RTPS padding uses the core finalizer. Strict receive framing, no automatic vendor profiles.
Registry must outlive the plan and instances, no concurrent changes or aliasing of input with destination.

Manual offline build, no GitHub Actions required:
```sh
cmake -S adapters/dynamic_type -B build-adapter -DCMAKE_BUILD_TYPE=Release
cmake --build build-adapter
ctest --test-dir build-adapter --output-on-failure
# Both pinned source trees must be present locally for full integration:
cmake -S adapters/dynamic_type -B build-dss-adapter -DDSS_DYNAMIC_TYPE_SOURCE=/path/to/DynamicType -DCMAKE_BUILD_TYPE=Release
cmake --build build-dss-adapter --target test_final_adapter
ctest --test-dir build-dss-adapter -R adapter_final_roundtrip --output-on-failure
```
Status: layout helper/test passed GCC 14.2 x86_64 strict warnings and ASan/UBSan in local session.
Full adapter and round-trip candidate not compiled yet: private checkout cannot be mounted/cloned in the local execution environment.
Do not count intended round-trip/10 MiB cases as passed. Next: exact source snapshots, full build, differential tests, cached slots/workspace, nested metadata and performance.
