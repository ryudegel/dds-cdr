set -eu
mkdir -p out
for file in src/*.cpp;do g++ -std=c++17 -O3 -DNDEBUG -fPIC -Wall -Wextra -Werror -Iinclude -c "$file" -o "out/$(basename "$file").o";done
ar rcs out/candidate.a out/*.cpp.o
bash test.sh >out/tests.log 2>&1
bash san.sh >out/san.log 2>&1
grep -c ' passed' out/tests.log
grep -c sanitized out/san.log
