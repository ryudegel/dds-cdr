#!/usr/bin/env bash
# DCR-922 checkout in x17src. Build XTypes once, link the Core objects for each mode separately.
set -euo pipefail
mkdir -p x17obj
d=x17src/adapters/dds_cdr
targets=(matched_receive native_dynamic_codec native_dynamic_codec_extended psm_dynamic_codec native_text_codec native_final_aggregate_codec native_octet_stress)
files=(x17src/src/*.cpp x17src/support/TypeSupportConversion.cpp "$d"/{DynamicCodec,DynamicDecode,DynamicTypeSupport,CanonicalKeyProjection,VerifiedBindingImport,VerifiedTypeImport,OrdinaryTypeInformation,TypeObjectWire}.cpp)
for name in "${targets[@]}"; do files+=("$d/${name}_test.cpp"); done
printf '%s\n' "${files[@]}" | xargs -n1 -P4 bash -ec '
  echo "Compiling $1"
  g++ -std=c++17 -O1 -DNDEBUG -Icore/include -Ix17src/include -Ix17src/adapters/dds_cdr -Ix17src/adapters/dds_cdr/include -c "$1" -o "x17obj/$(basename "$1" .cpp).o"
' _
for mode in base auto portable; do
    for t in "${targets[@]}"; do
        g++ -pthread "x17obj/${t}_test.o" x17obj/[A-Z]*.o "p$mode"/*.o -o x17obj/run
        x17obj/run
        echo "$mode $t PASS"
    done
done
