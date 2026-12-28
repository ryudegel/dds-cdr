set -eu
mkdir -p out/san
export ASAN_OPTIONS=detect_leaks=0
flags="-std=c++17 -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -fno-pie -no-pie -Iinclude"
export flags
printf '%s\n' src/*.cpp | xargs -P4 -n1 sh -c 'g++ $flags -c "$0" -o "out/san/$(basename "$0").o"'
for t in test_value test_buffer test_size test_borrowed_input test_bulk_append test_output_alias test_frame_boundary;do
  g++ $flags "tests/$t.cpp" out/san/*.o -o "out/san/$t"
  "out/san/$t"
  echo "$t sanitized"
done
