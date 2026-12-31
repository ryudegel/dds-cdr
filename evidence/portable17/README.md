# CPU·컴파일러 최적화 분리 검증

2026-12-31. 비교 기준은 dds-cdr main `429bf37a4e96d734f91e26888d280a8682583f33`이다. 제품 소스는 XTypes가 고정한 508825bf 작업본과 일치했다. XTypes 저장소의 Core 고정값은 변경하지 않았다.

## 구현 결정

- `Optimizations.h`에서 컴파일 대상 기능을 선택한다. `DDS_CDR_PORTABLE_ONLY=ON`은 CMake에서 Core와 연결 대상에 매크로 값 1을 전달한다. Core와 자체 시험의 언어 모드를 C++17로 정하고 컴파일러 언어 확장을 끈다. 미확인 컴파일러에 GCC 경고 옵션을 강제하지 않는다.
- `CdrBuffer.cpp`에서 전용 분기를 제거했다. GCC 14.2 Release에서 대용량 배열 함수의 noinline 힌트를 제거해도 CdrBuffer.o가 같았다. 스택 사용 보고서에서 배열 쓰기 함수 128 B, 별도 대용량 처리 함수 4,224 B를 확인했다. 할당 실패 시험은 전용 속성 대신 시험 안에서만 함수 포인터를 통해 free를 호출한다.
- `src/detail/ByteSwap.h`가 바이트 변환을 담당한다. 32·64비트 전용 함수를 모두 제거한 후보는 원소 3개인 역순 배열 읽기에서 폭별 18.55~24.39% 지연 증가를 보였다. 64비트 함수만 제거한 경우 1,025개 8바이트 읽기 지연이 93.94% 증가했다. 32비트만 제거한 경우 3개 8바이트 읽기가 25.73% 느렸다. 별도 CPU 7에서 48쌍을 비교한 결과로 코드 배치에도 영향을 받는다. 원본은 experiments.tar.xz의 byte_check/pairs3.csv, pairsummary3에 있다. MSVC 전용 16비트 경로는 측정하지 못해 기본 모드에서 유지했다.
- `UnicodeSse2.h`에 SSE2를 격리했다. `UnicodeCommon.h`는 UTF-8 후속 검사와 UTF-16 마커 정책을 공유한다. `UnicodePortable.h`에 일반 UTF-16 검사를 두었다. 모드에 따라 달라지는 inline 구현은 서로 다른 이름을 사용한다. 송수신 API와 Basic / Strict 규칙을 유지했다.
- 첫 분리 후보는 짧은 문자열에서 변동이 있었고, 공통 경로의 ASCII 4 KiB 읽기 지연도 증가했다. 16바이트 단위 ASCII 탐색 후보는 일부 혼합 문자열 쓰기 지연을 늘렸다. 두 후보 모두 제외하고 기존 컴파일 결과를 보존하는 경계를 택했다.

## 검증 범위

Linux x86-64 Intel Xeon Platinum 8573C, GCC 14.2.0. CMake 실행 파일이 없어 GCC로 직접 빌드했다. CMake 구성과 CTest 실행, Windows/MSVC, Clang, ARM, 실제 빅 엔디언 CPU, RTOS, Fast-CDR 등 외부 벤더 연동은 별도 확인 대상이다. ASan 실행에서 LeakSanitizer는 비활성화했다. 이 변경은 제품 출시 판정이 아니다.

- 기존·기본·순수 빌드마다 독립 시험 36개와 CTest 등록 벤치마크 4개를 실행했다. UTF-8 참조 검사 4,930,632건, UTF-16 비교 15,812,670건, 996개 할당 실패 주입, 퍼징, 대용량 페이로드와 롤백이 포함된다.
- 두 신규 설정에서 ASan+UBSan 8개씩 실행했다. `-M` 의존성 검사에서 순수 모드가 SIMD·intrinsic 헤더를 포함하지 않음을 확인했다. GCC의 `-mno-sse2` 타깃으로 전체 Core 구문 검사도 수행했다.
- XCDR1/2, LE/BE, Basic/Strict, 14개 길이로 문자열과 비정렬 배열을 조합한 112개 샘플 2,497,776바이트가 기존·기본·순수 간 완전히 일치했다. 세 송신기와 세 수신기의 9개 조합 모두 같은 값을 복원했다.
- XTypes DCR-922 `f4fe2abbea80fdda549d6f0109d00769972af665` 소비자 시험 7개씩을 별도 연결했다. 최초 혼합 작업본의 aggregate 시험은 기존판에서도 실패했다. 구버전 시험은 1바이트 문자열 교체 시 할당을 가정했다. DCR-922의 원본 시험은 인라인 교체와 힙 교체를 별도 확인한다. TypeView와 ValueLayout 등 소비자 소스를 같은 리비전으로 맞춘 후 재빌드했다. 시험 조건이나 XTypes 원격 코드를 수정하지 않았다.

## 재현

작업 디렉터리 아래에 변경된 저장소를 core, 비교 기준을 cdr_base, 위 XTypes 리비전을 x17src로 준비한다. 시험 외의 외부 벤더 의존성은 필요 없다. GCC, binutils, Bash, Python 3, taskset을 사용한다. 기본 CPU 3을 사용할 수 없으면 CPU 환경 변수로 한 코어를 지정한다.

```bash
set -eu
ev=core/evidence/portable17
bash "$ev/build.sh" cdr_base pbase auto
bash "$ev/test.sh" pbase
for mode in auto portable san-auto san-portable; do
  bash "$ev/build.sh" core "p$mode" "$mode"
  bash "$ev/test.sh" "p$mode"
done
bash "$ev/wire.sh"
bash "$ev/oldplain.sh"
bash "$ev/verify.sh"
bash "$ev/xtypes.sh"
bash "$ev/compare.sh"
python3 "$ev/report.py"
```

`oldplain.sh`는 기존 소스의 분기만 임시 복사본에서 끈다. 운영체제와 표준 라이브러리 헤더의 사전 정의는 건드리지 않는다. wire.sh와 verify.sh의 바이너리 일치 검사는 이번 GCC 버전과 옵션에 한정된 검증이며 다른 컴파일러의 지원 조건이 아니다.

## 측정법

동일 프로세스에서 한 CPU에 고정하고 각 샘플의 실행 순서를 고정 시드로 섞었다. 워밍업 2회를 제외하고 64회씩 std::clock 프로세스 CPU 시간을 측정했다. 첫 측정은 다른 시험과 일부 겹쳐 overlap 디렉터리에 보관했다. 최종 측정은 다른 빌드와 시험을 모두 마친 후 다시 실행했다. 실시간 지연 보장이나 p99 측정은 범위에 포함하지 않았다.

- base는 기존 기본값, control은 같은 라이브러리의 복사본, auto는 변경 후 기본값, plain은 기존 공통 구현, portable은 새 순수 C++17 모드이다.
- summary.csv의 시간은 ns 단위 중앙값, delta는 회차별 시간 비율에서 1을 뺀 백분율의 중앙값이다. 양수는 느려짐을 뜻한다. slower는 기준보다 시간이 길었던 회차 수이다. 전체 수치는 72개 항목별 변화율의 중앙값이다.
- swap의 width는 바이트 폭, size는 원소 개수이며 0은 단일 스칼라이다. string은 width 1이 UTF-8, 2가 UTF-16이며 size는 바이트 수다. 플래그 비트 값은 1 쓰기, 2 Strict, 4 BE, 8 XCDR1, 16 ASCII 또는 한글 BMP이고 미설정 시 각각 읽기, Basic, LE, XCDR2, 혼합 문자열이다.

## 결과

| 비교 | 전체 72개 | 변환 24개 | 문자열 48개 |
|---|---:|---:|---:|
| 기존판 복사본 / 기존판 | -0.20% | +0.35% | -0.26% |
| 변경 후 기본 / 기존판 | 0.00% | -0.43% | 0.00% |
| 순수 모드 / 기존 공통 구현 | +0.03% | +0.13% | 0.00% |
| 순수 모드 / 기존판 | +4.27% | +1.44% | +7.33% |

기본 빌드의 10개 객체 파일 및 벤치마크용 공유 라이브러리는 기준과 바이트 단위로 동일하다. 개별 항목의 -9.36~+7.73% 차이는 같은 코드에서도 발생한 측정 편차이다. 기존 공통 구현과 새 순수 모드는 CdrBuffer.o가 동일했고 ValueCodec.o는 내부 심볼명이 달라도 실행 섹션 11,869바이트가 일치했다. 해당 GCC 구성에서 분리 자체에 따른 성능 저하를 확인하지 못했다.

순수 모드를 선택하면 최적화 효과가 사라진다. 4 KiB 혼합 문자열의 XCDR2 LE Strict 측정에서 기본 모드는 순수 모드보다 UTF-8 읽기 66.61%, 쓰기 57.05%, UTF-16 읽기 89.59%, 쓰기 88.90% 시간이 짧았다. Basic은 Unicode 전체 검사를 수행하지 않아 이 차이를 일반화할 수 없다. 두 모드 모두 기존 검증 정책을 따른다.

[항목별 결과](summary.csv) · [집계](aggregate17.log) · [기본 바이너리 비교](comparison17.log) · [공통 구현 비교](verify17.log) · [와이어 검사](wire17.log) · [XTypes 시험](xtypes17.log)

- raw.tar.xz에 빌드, 시험, sanitizer, 퍼징 로그와 측정 원본을 저장했다. overlap 하위는 동시 실행한 예비 측정이다.
- experiments.tar.xz에 바이트 변환과 Unicode 분리 후보, 기각한 구현, 실험 코드와 원본, 초기 검토 및 대응을 저장했다. trials17/fourth의 XTypes 혼합 검증은 소스 버전 불일치로 무효이며, 최종 판정에는 raw.tar.xz의 xtypes17.log만 사용했다.
- 두 압축 파일은 각각 독립된 디렉터리에 풀어 `sha256sum -c SHA256SUMS`로 내부 자료를 확인할 수 있다. 압축 파일 해시는 이 디렉터리의 SHA256SUMS에 있다.
