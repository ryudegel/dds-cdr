# Open-source vendor interop: first-stage execution

Owner explicitly requested open-source vendor tests; RTI deferred. All changes in this private repository, only anonymous read/install of public dependencies, before private checkout. No upstream issues, pushes, PRs or uploads. Test data synthetic. Offline namespace/container execution; no real DDS transport or private product datasets.

| Vendor | Actual API | Scope | Status |
|---|---|---|---|
| Fast-CDR 2.3.2 pinned | C++ Cdr | Existing 16 map cases both versions/orders Linux+Windows | current rerun requested by workflow change |
| Fast DDS 2.11.2 Ubuntu noble package | DynamicPubSubType | XCDR1 final struct, 5 sizes, native output order | first implementation, CI pending |
| Cyclone DDS Python 11.0.1 | IdlStruct serialize/deserialize | FINAL/APPENDABLE, both versions/orders, 5 sizes (40 cases) | first implementation, CI pending |
| OpenDDS 3.23 | C++ Serializer | raw final struct, both versions/orders, 5 sizes (20 cases) | first implementation, CI pending |

Each new test uses synthetic uint32, uint64 and string samples (0, 1, 7, 65537, 131073 chars) and verifies semantic equality in both directions. CDR byte equality is reported separately (not assumed necessary for semantic interop). No claim of native BE hardware. Initial Fast DDS test deliberately targets older available apt package, not modern XCDR2 Fast DDS. Cyclone Python is a separate codec from Cyclone C core. OpenDDS raw Serializer is not IDL-generated type support. Extend to mutable, optional, union, LC0–7, map, nonprimitive collections and generated type support after these first-stage results. No release gate waived.

Public API references: https://cyclonedds.io/docs/cyclonedds-python/latest/cyclonedds.idl.html ; https://fast-dds.docs.eprosima.com/en/v2.14.8/fastdds/dynamic_types/serialization.html ; https://opendds.readthedocs.io/en/latest-release/devguide/quickstart/docker.html ; https://packages.ubuntu.com/noble/libfastrtps-dev .
