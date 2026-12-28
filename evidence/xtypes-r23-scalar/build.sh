set -eu
for file in src/CdrBuffer.cpp src/CdrSizeCalculator.cpp; do
 g++ -std=c++17 -O3 -DNDEBUG -fPIC -Wall -Wextra -Werror -Iinclude -c "$file" -o "out/$(basename "$file").o"
done
ar rcs out/candidate.a out/*.o
for mode in base candidate;do g++ -std=c++17 -O3 -DNDEBUG -Iinclude tests/bench_scalar.cpp out/$mode.a -o out/$mode;done
