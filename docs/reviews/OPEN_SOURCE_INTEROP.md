# Open-source vendor interop: first-stage execution

Owner explicitly requested open-source vendor tests; RTI deferred. All changes in this private repository, only anonymous read/install of public dependencies, before private checkout. No upstream issues, pushes, PRs or uploads. Test data synthetic. Offline namespace/container execution; no real DDS transport or private product datasets.

| Vendor | Actual API | Scope | Status |
|---|---|---|---|
| Fast-CDR 2.3.2 pinned | C++ Cdr | Existing 16 map cases both versions/orders Linux+Windows | current rerun requested by workflow change |
| Fast DDS 2.11.2 Ubuntu noble package | DynamicPubSubType | XCDR1 final struct, 5 sizes, native output order | first implementation, CI pending |
| Cyclone DDS Python 11.0.1 | IdlStruct serialize/deserialize | FINAL/APPENDABLE, both versions/orders, 5 sizes (40 cases) | first implementation, CI pending |
| OpenDDS official release image (digest pinned; version to be confirmed at runtime) | C++ Serializer | raw final struct, both versions/orders, 5 sizes (20 cases) | first implementation, CI pending |

Each new test uses synthetic uint32, uint64 and string samples (0, 1, 7, 65537, 131073 chars) and verifies semantic equality in both directions. CDR byte equality is reported separately (not assumed necessary for semantic interop). No claim of native BE hardware. Initial Fast DDS test deliberately targets older available apt package, not modern XCDR2 Fast DDS. Cyclone Python is a separate codec from Cyclone C core. OpenDDS raw Serializer is not IDL-generated type support. Extend to mutable, optional, union, LC0–7, map, nonprimitive collections and generated type support after these first-stage results. No release gate waived.

Public API references: https://cyclonedds.io/docs/cyclonedds-python/latest/cyclonedds.idl.html ; https://fast-dds.docs.eprosima.com/en/v2.14.8/fastdds/dynamic_types/serialization.html ; https://opendds.readthedocs.io/en/latest-release/devguide/quickstart/docker.html ; https://packages.ubuntu.com/noble/libfastrtps-dev .

## First execution results (bee7c79)
- Cyclone Python CI 47364677044 job 145151121281: 40/40 both-direction value equality, 40/40 exact wire bytes. FINAL/APPENDABLE, XCDR1/XCDR2, LE/BE, 0/1/7/65537/131073 chars.
- Fast DDS 2.11.2 CI 47364677044 job 145151121779: 5/5 both-direction value equality and exact bytes; native XCDR1 DynamicPubSubType. Not a Fast DDS XCDR2 or RTPS transport claim.
- Fast-CDR 2.3.2 CI 47364676965 Linux job 145151125303: 16/16 map raw bytes, both directions and self roundtrips; Windows result not yet collected.
- OpenDDS initial job 145151121832 failed before checkout: documented DDS-3.23 tag returned manifest unknown. Replace with immutable public official package digest sha256:4c90445b5829d53e5877bf4fb40c9ba193718aadba3b614532f3849e784e72e2 (listed for latest-release on https://github.com/OpenDDS/OpenDDS/pkgs/container/opendds); identify actual version in subsequent logs. No OpenDDS serialization conclusion yet.
- Raw selected test log rows archived in evidence/bee7c79-vendor-first-pass.csv. New push reruns three vendor jobs; all scope limits remain. RTI deferred. No private source transfer to public repositories.
