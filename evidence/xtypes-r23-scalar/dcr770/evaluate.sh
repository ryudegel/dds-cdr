set -eu
g++ -std=c++17 -O3 -DNDEBUG -fPIC -Wall -Wextra -Werror -Iinclude -c src/CdrBuffer.cpp -o out/CdrBuffer.cpp.o
ar rcs out/candidate.a out/*.cpp.o
for m in base candidate; do g++ -std=c++17 -O3 -DNDEBUG -Iinclude tests/bench_scalar.cpp out/$m.a -o out/$m;done
for i in 1 2 3 4 5 6;do order='base candidate'; if [ $((i%2)) = 0 ];then order='candidate base';fi; for m in $order;do taskset -c 2 out/$m >out/$m-$i.csv;done;done
