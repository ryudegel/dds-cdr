#!/bin/bash
set -euo pipefail
set -x
old=$(realpath "$1"); new=$(realpath "$2"); evidence=$(realpath "$3"); build=$(realpath -m "$4"); cxx=${CXX:-g++}; shift 4
flags=(-std=c++17 -O2 -g -DNDEBUG -Wall -Wextra -Werror "$@")
mkdir -p "$build"/{old,new,active,clients}
for rev in old new; do root=$old; if [[ $rev = new ]]; then root=$new; fi
 "$cxx" "${flags[@]}" -fPIC -shared -Wl,-soname,libcdr_abi_probe.so -I"$root/include" "$root"/src/*.cpp -o "$build/$rev/libcdr_abi_probe.so"
 nm -D --defined-only "$build/$rev/libcdr_abi_probe.so" | awk '{print $3}' | grep '^_ZN3dds3cdr\|^_ZNK3dds3cdr' | sort -u > "$build/$rev-symbols.txt"
done
comm -23 "$build/old-symbols.txt" "$build/new-symbols.txt" > "$build/missing-symbols.txt"
c++filt < "$build/missing-symbols.txt" > "$build/missing-demangled.txt"
# Diagnostic DSO exports inline implementation details that production OBJECT builds hide.
{ grep -v 'dds::cdr::detail::' "$build/missing-demangled.txt" || true; } > "$build/missing-nondetail.txt"
test ! -s "$build/missing-nondetail.txt"
cp "$build/old/libcdr_abi_probe.so" "$build/active/"
for name in abi-probe test_buffer test_storage test_borrowed_input test_value test_collection test_aggregate test_mutable_union test_decode_budget test_output_exchange test_size test_stability test_large_payload; do
 src="$old/tests/$name.cpp"; if [[ $name = abi-probe ]]; then src="$evidence/abi-probe.cpp"; fi
 "$cxx" "${flags[@]}" -I"$old/include" "$src" -L"$build/active" -lcdr_abi_probe -Wl,-rpath,'$ORIGIN/../active' -o "$build/clients/$name"
done
(cd "$build/clients"; sha256sum * > ../clients.sha256)
for rev in old new; do
 cp "$build/$rev/libcdr_abi_probe.so" "$build/active/"
 sha256sum "$build/active/libcdr_abi_probe.so"
 (cd "$build/clients"; sha256sum -c ../clients.sha256)
 ldd "$build/clients/abi-probe"
 for client in "$build"/clients/*; do echo "RUN $rev $(basename "$client")"; "$client"; echo "PASS $rev $(basename "$client")"; done
done
