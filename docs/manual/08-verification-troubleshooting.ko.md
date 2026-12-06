# 08. 성능, 회귀시험 및 문제 해결

## 1. 검증 범위와 증거

기능 기준 `b570d44`의 Gemini 종합/재리뷰(GO, 로컬 범위) 및 Claude 집중 정적 리뷰(명시적인 GO는 없으며 발견 사항 모두 대응 판정)를 보존한다. 리뷰어가 직접 실행하지 않은 시험은 우리 환경의 실행 증거와 구분한다. [Gemini 최종 원문](../reviews/gemini/b570d44-final-rereview.ko.md), [Claude 최종 원문](../reviews/claude/b570d44-final-rereview.ko.md), [Claude 대응](../reviews/claude/b570d44-final-intake.md), [보류 검증](../reviews/DEFERRED_VALIDATION.md).

| 검증 | 결과/설명 |
|---|---|
| 기존 통합 기능 시험 | GCC Release 40/40, Clang ASan/UBSan 40/40, 강제 Portable 40/40 |
| 기존 최종 퍼징 | 동일 기능 기준의 libFuzzer 200만 회, 2개 seed, 최대 4098B, 발견된 오류 0건 |
| 메모리 실패 주입 | 996회, 일반 new/new[] 계측의 로컬 STL 기준 |
| Linux ABI 진단 | 기존 헤더로 빌드한 13개 실행파일, 두 컴파일러의 old/new 라이브러리 실제 교체 52회 |
| 외부 OBJECT 통합 | C API 진단용 소비자 1/1, 내부 CDR 심볼 및 별도 코어 DSO 의존성 없음 |
| 최초 엔진 대비 측정 | ba20a73 비교, 896개 조건 × 5개 프로파일 × 7회, 31,360 측정 배치 |

이 표는 기능 기준에 실제 수행한 역사적 증거이다. 문서화 최종 후보의 실행 결과는 [최종 체크포인트](../../evidence/doc-final/20261206/README.md)에 기록한다. 전처리 결과의 동일성은 검증한 빌드 옵션에 한정되며 모든 플랫폼의 바이너리 동일성이나 표준 적합성 인증을 의미하지 않는다.

## 2. 성능의 선택 기준

Basic은 유효한 Unicode 입력을 전제로 한다. Strict는 비신뢰 입력에서 명시하며 Unicode validation 비용이 추가된다. Basic 기본값을 유지한다는 결정은 신뢰 경계를 생략해도 된다는 의미가 아니다.

기능 기준의 ba20a73 대비 대용량(64KiB~10MiB) Basic 재사용 역직렬화 시간 비율(최초 엔진=1, 조건별 중앙값을 묶은 그룹 중앙값): octet 0.6764, UInt32 0.3898, UInt64 0.3298, ASCII UTF-8 0.9745, 한글 UTF-8 0.9728, 혼합 UTF-8 0.9677, BMP UTF-16 0.2874. 속도 배율은 비율의 역수이다. 모든 개별 조건이 개선되지는 않았다. 소형 신규 UTF-8 역직렬화의 일부 그룹 중앙값은 9.4~11.6% 증가했고, Strict 한글 대용량 재사용 읽기는 검증하지 않던 최초 엔진 대비 약 9.59배의 시간으로 기능이 동일하지 않다. 이 수치를 실제 DSS 제품 성능 또는 현재 하드웨어의 p99로 해석하지 않는다.

1MiB XCDR2 LE Basic의 일반 할당 호출 측정: UTF-8 신규 쓰기 3→1, UTF-16/octet 2→1, 재사용 쓰기 0회 및 재사용 읽기 0회. 해당 조건의 결과이며 모든 STL/allocator에 대한 보장은 아니다. `reserve_output`과 `reset_output`, `exchange_output`, `borrow_input`, destination capacity reuse를 목적에 맞게 사용한다. `release_storage`는 용량까지 반환하므로 매 반복에서 호출하면 재사용 이점이 없다. 단일 할당 예약은 길이 필드 성장 때만 적용된다. C++17 객체 수명 안전성을 희생하는 reinterpret_cast 및 측정상 이득 없는 SWAR/청크 후보는 기각했다.

## 3. 회귀시험과 독립 재현

```sh
cmake -S . -B build-san -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DDDS_CDR_BUILD_TESTS=ON -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-san --parallel 2
ASAN_OPTIONS=halt_on_error=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ctest --test-dir build-san --output-on-failure --no-tests=error
cmake -S . -B build-portable -G Ninja -DCMAKE_BUILD_TYPE=Release -DDDS_CDR_BUILD_TESTS=ON -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_FLAGS=-U__SSE2__
cmake --build build-portable --parallel 2
ctest --test-dir build-portable --output-on-failure --no-tests=error
```

| 대표 시험 | 의도 |
|---|---|
| test_buffer/storage/borrowed_input/output_exchange | 저장소 상태, alias, 수명, 소유권 및 용량 재사용 |
| test_stability/depth_contract/decode_budget/composite_budget | 중첩 guard, 예외/실패 Rollback, 예산과 깊이 경계 |
| test_allocation_rollback | 각 실제 할당 위치의 bad_alloc 주입, staging 및 재시도, 32/8 초과 인덱스 |
| test_utf8_scalar/test_utf16_scalar/test_unicode | 독립 scalar oracle, SIMD/Portable 경계, marker와 malformed Unicode |
| test_value/large_payload/float128_array | 값/배열/Sequence, 64KiB 초과, canonical binary128 |
| test_map_profile/aggregate/mutable_union/review_evolution | schema/profile/golden, 멤버 순서 및 unknown MU, Optional/Union |
| test_size/compact_member/sized_member/reused_length | 실제 writer 크기 및 LC/PID 길이 계약 |
| test_frame_boundary/rtps_options/xcdr1_extensions/xcdr1_compat_options | 프레이밍 및 호환 범위 |

CTest 40개에는 일부 benchmark target이 포함된다. CTest 시간은 성능 비교 지표가 아니다. 실제 성능 재현에는 `evidence/final-integrated/20261205/bench-final.cpp`, run.sh, analyze.py와 고정 소스 manifest를 사용한다. 동시에 빌드/퍼징하지 않고 동일 CPU 및 compiler flags로 교대 측정한다. 원본 CSV와 기각 후보를 별도 보존한다.

Fuzzing: Clang의 libFuzzer 지원 필요(외부 DDS SDK 없음).

```sh
clang++ -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer -Iinclude tests/fuzz/fuzz_cdr.cpp src/*.cpp -o fuzz-cdr
python tests/fuzz/make_seeds.py seeds
mkdir corpus
cp -a seeds/. corpus/
ASAN_OPTIONS=halt_on_error=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ./fuzz-cdr corpus -runs=1000000 -seed=20261210 -max_len=4098 -len_control=0 -artifact_prefix=./
```

퍼저는 19개 읽기 API, Basic/Strict, owned/borrowed, 출력 용량 재사용, rollback 및 exact budget probe를 검사한다. 플래그 일부가 서로 연관된 조합이고 모든 가능한 입력을 전수 검증한 것은 아니다. 새 실행은 새 corpus 디렉터리와 별도 로그를 사용한다. 발견 시 재현 입력과 SHA를 보관한다. 실제 ARM64/BE와 Windows Debug, 추가 조합의 퍼징은 잔여 검증이다.

## 4. 문제 해결

| 증상 | 확인/조치 |
|---|---|
| 첫 header 읽기 실패 | RTPS/XTYPES context, 전체 프레이밍 길이, CdrBuffer 버전/Endian 설정. write 후 seek만 하지 말고 새 샘플 load/borrow로 원점을 초기화. |
| 문자열 실패 | bound의 바이트/UTF-16 단위, 종결 NUL, leading BOM/trailing NUL, Strict Unicode, 예산 확인. 검사를 우회하지 않는다. |
| Primitive Sequence 실패 | count*width, 원소 수/바이트 상한, split/shared 예산, 소스/출력 alias, 샘플 길이 확인. |
| Mutable 실패 | PID/LC 길이, MU, 중복/필수 ID, XCDR1 sentinel, DHEADER, local origin, profile 확인. |
| 외부 객체가 일부 변경됨 | ReadTransaction은 stream만 복원한다. composite은 decode_atomic/staging으로 외부 publication을 격리한다. |
| size 불일치 | 실제 writer의 header 형태/정렬 원점, LC5~7 count 재사용, XCDR1 member origin, RTPS 후행 패딩 확인. |
| 할당이 많음 | 동일 버퍼와 destination 재사용, reserve 총량, 실제 크기와 프로파일 확인. 일반 allocator 계측과 STL Debug proxy 차이 구분. |
| Windows C4819/주석 깨짐 | UTF-8 소스와 /utf-8, 실제 VS toolset 설정 확인. 코드페이지 변환으로 원본을 훼손하지 않는다. |
| ASan/UBSan 보고 | 실패 재현 input, 버전, 컴파일러, 옵션, seed 및 원본 stack trace를 저장하고 정확한 코드로 재현한다. |

## 5. 완료 범위 및 후속 작업

1차는 로컬 독립 CDR 구현 및 문서 기준이다. 네트워크/제품 검증은 별도 gate이다. Windows/MSVC, ARM64, native BE, libc++, 32-bit, 최신 오픈소스 벤더 Traditional/Modern C++, DSS legacy 실제 비교 및 UMAA 64KiB 초과 E2E를 관리한다. 남은 검증은 [DEFERRED_VALIDATION](../reviews/DEFERRED_VALIDATION.md), [REVIEW_GATE](../../REVIEW_GATE.md) 및 [HANDOVER](../../HANDOVER.md)를 따른다. 원본 증거 전송 backlog가 있으면 별도 보존 및 이관하며 해시만으로 원본 보관 완료라 주장하지 않는다.
