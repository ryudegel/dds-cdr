## 2026-12-28 · XTypes R2.3 scalar performance candidate

사용자 승인으로 별도 xtypes-r23-scalar-performance 브랜치에서 Core 최적화를 진행한다. main은 변경하지 않는다. 기준 ca72e43a1d5086970b1f3336dcf70099e3afd8bd 및 XTypes 기존 pin f9363e7a68124da5746da2ca1a2cc6383116c353의 Core 소스는 동일하다. 후보 9bf67f579e0abb821f5bec50bad4392ba93e4fac은 API와 레이아웃 변경 없이 CdrBuffer의 폭별 복사, 폭 1 append, 단일 읽기 경계 확인과 CdrSizeCalculator 정렬 계산을 변경했다.

Linux x86-64 GCC 14.2.0에서 Core 36개 및 XTypes DCR-765 코덱 6개 시험 통과. ASan+UBSan 6개 통과. ptrace 환경에서 LeakSanitizer 실행 실패로 누수는 미검증이다. 고정 CPU의 6회 교차 실행에서 스칼라 쓰기 25.84 → 21.99 ns, 읽기 20.45 → 13.67 ns. 전체 응용 성능과 Windows 결과는 별도 확인한다. 

Intel Xeon Platinum 8573C, Linux x86-64, GCC 14.2.0. 저장소 루트에 out을 생성하고 이 디렉터리의 스크립트를 루트에서 사용한다. 기준 커밋의 src/*.cpp를 각각 g++ -std=c++17 -O3 -DNDEBUG -fPIC -Wall -Wextra -Werror -Iinclude -c 로 out/<name>.cpp.o에 빌드하고 ar rcs out/base.a out/*.o 로 묶는다. 후보에서 동일 out을 유지하고 bash build.sh, bash test.sh, bash san.sh, bash measure.sh, python3 stats.py 순서로 실행한다. CPU 2에 접근할 수 있어야 한다.

bench_scalar의 1~3은 기준 먼저, 4~6은 후보 먼저 실행한 예비 자료다. 4~6은 sanitizer와 시간이 겹쳐 제외했다. 7~12만 CPU 2 고정 및 순서 교대로 판정한다. 각 조건의 6회 중앙값을 구한 뒤 40개 조건을 동일 가중으로 평균한다. mode 0은 reset과 prefix를 포함한 쓰기, mode 1은 seek를 포함한 읽기다. 동작별 편차는 개별 CSV를 참고한다.

tests.log는 Core 단독 시험, san.log는 누수 검사 제외 주소·미정의 동작 검사, lsan.log는 최초 누수 확인 실패 기록이다. integration.log는 dds-xtypes cb4607351f1f4cec3fb00f0df723158431561919의 기존 Linux GCC -O0 -DNDEBUG 객체 라이브러리에 후보 Core 객체 10개를 ar rcs로 교체하고 각 시험 객체를 g++ -pthread로 다시 링크한 결과다. CMake 및 Windows는 해당 로컬 실행 범위에서 제외했다.
