# Gemini 독립 코드 리뷰 요청 — dds-cdr 1차 코어 후보
기준 원본 SHA: f3ab31ef81dc86513ce0d9da9c8d8fd88d51b704
C++17 / Windows·Linux x64 / OMG DDS-XTypes 1.3 (formal/2020-02-04), XCDR1/XCDR2 및 Classic CDR.
목적: DynamicType/DSS용 독립 CDR 코어. 본 ZIP은 원본 코어 및 독립 실행 시험/벤치마크의 선별 스냅샷이며 제품 어댑터, CI 설정, 기존 리뷰 결론, 실제 운용 데이터는 제외했다.
이전 개발자의 결론을 전제하지 말고 전체 include/, src/ 및 tests/를 독립 검토하라. 직접 코드를 수정하거나 저장소에 게시하지 말라.

## 집중 검토
1. DDS-XTypes 1.3 wire format: alignment/origin/padding, endian, encapsulation (RTPS vs XTypes), PID/EMHEADER/DHEADER, flags/MU/LC, length, sentinel, optional/union/map/sequence/array, evolution, Classic CDR.
2. 표준 printed map과 COUNTED 등 명시적 compatibility profile 구분. 벤더별 legacy opt-in을 규범 기본값으로 오인하지 말고 표준 조항/표/규칙과 후속 개정을 구분.
3. buffer ownership/borrow/exchange, aliasing(전체 capacity/객체/간접 저장소), arithmetic overflow, malformed input, recursion/budget, zero-progress, exception/nested transaction rollback, staged publication, callback contract, UB.
4. 크기 계산과 실제 wire bytes parity, 복사/할당/성능 병목, native vs swapped, fresh vs reuse, 64KiB 경계 및 128KiB/1MiB/10MiB. 실제 성능 실측과 가설 구분.
5. 기존 테스트의 결함/누락, 독립 golden vectors, sanitizer 및 fuzz, OS/32-bit/endian 이식성, API/ABI 계약 및 DSS 통합 위험.
6. 가능한 로컬 환경에서 아래 시험을 실제 수행. 불가능하면 정적 분석이라고 명시. GitHub Actions, 외부 업로드, 추가 벤더 시험 및 RTI 실행은 요청하지 않는다.
```sh
cmake -S . -B build -DDDS_CDR_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake -S . -B build-asan -DDDS_CDR_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
cmake --build build-asan
ctest --test-dir build-asan --output-on-failure
```
벤더 선택 옵션 DDS_CDR_BUILD_FASTCDR_INTEROP 기본 OFF 유지. 성능은 동일 환경/컴파일러/옵션/데이터/반복에서 비교하고 원시 수치를 남길 것. 실제 UMAA와 DynamicType 비교는 이 패키지에 없어 미검증으로 표시.

## 결과
결함 ID / P0~P3 / 파일·함수·원본 줄 / 표준·계약 근거 / 최소 재현 코드 또는 bytes / 예상·실제 / 수정안 / 회귀시험 / 확신도.
재현됨·정적 의심·성능 가설을 구분. 실제 실행한 명령/환경/결과와 미수행 범위를 분리. 발견하지 못한 항목을 통과로 단정하지 말라.
마지막에 1차 코어 승인 가능 여부, 필수 수정, 남은 검증과 제품 적용 여부를 별도로 판정. 기존 테스트 성공만으로 승인하지 말라.
