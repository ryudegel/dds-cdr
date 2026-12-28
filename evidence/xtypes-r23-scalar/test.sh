set -eu
ulimit -c 0
printf '%s\n' tests/test_*.cpp | xargs -n1 -P4 sh -c '
  name=$(basename "$0" .cpp)
  g++ -std=c++17 -O2 -Iinclude "$0" out/candidate.a -o out/$name && ./out/$name && echo "$name passed" || { echo "$name FAILED";exit 1; }
'
