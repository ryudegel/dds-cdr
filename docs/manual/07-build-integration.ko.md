# 07. Windows/Linux 오프라인 빌드 및 소비자 통합

## 1. 구성과 지원 범위

기능 기준 `b570d44bf2b3270b06e15e65c5384c793a7332e9`. 1차는 OMG DDS-XTypes 1.3 기반 독립 C++17 코어이며, DDS 참여자·Writer/Reader·Discovery·RTPS 전송·IDL 파서·DynamicType 저장소는 포함하지 않는다. 엔진은 단독 네트워크 프로토콜 구현이 아니며 타입 의미, 호환성 정책 및 신뢰 경계를 스키마 인지 어댑터가 소유한다.

| 모듈 | 역할 | 파일 |
|---|---|---|
| 버퍼 | 소유/차용 저장소, 정렬, Endian, 복사, append, 읽기/쓰기 트랜잭션 | CdrBuffer.h/.cpp, CdrBufferStorage.cpp |
| 내부 예산 | 샘플별 작업/동적 payload 바이트 예산 | detail/DecodeBudget.h |
| 값 | 기본 값, 문자열, 배열 및 Sequence | ValueCodec.h/.cpp, detail/UnicodeValidation.h |
| 프레이밍 | RTPS/XTYPES 헤더, XCDR1 PID, XCDR2 DHEADER/EMHEADER | Encapsulation.h/.cpp, Xcdr1Codec.h/.cpp, Xcdr2Codec.h/.cpp |
| 호환 | XCDR1의 명시적 레거시 헤더/길이/꼬리 정책 | detail/Xcdr1Compat.h |
| Collection | ARRAY/SEQUENCE/MAP의 경계와 콜백 순회 | CollectionCodec.h/.cpp |
| Aggregate | FINAL/APPENDABLE/MUTABLE, Optional, Union, 멤버 추적 | AggregateCodec.h/.cpp, MutableUnionReader.cpp, detail/MutableMemberTracker.h |
| 크기 | 실제 할당 없이 와이어 길이 계산 | CdrSizeCalculator.h/.cpp |

공개 헤더는 `include/dds/cdr/`이며 `detail/`은 내부 구현이다. 정상 빌드에는 C++ 표준 라이브러리 외 필수 의존성이 없다. CMake 최소 3.16, C++17 컴파일러가 필요하다. CTest의 `--output-junit`을 사용하는 증거 수집 스크립트는 해당 옵션을 지원하는 최신 CMake/CTest를 준비한다(프로젝트 자체의 최소 CMake와 구분).

| 환경 | 1차 로컬 검증 상태 |
|---|---|
| Linux x86_64 GCC14.2 / Clang17 | 실제 빌드/CTest/ASan/UBSan, 강제 Portable 경로 검증 |
| Windows MSVC VS2019/2022 | C++17 빌드 대상, 현재 최종 후보의 실기 빌드/Debug STL/UTF-8 검증 미완료 |
| ARM64, native big-endian, 32-bit, libc++ | 실기 검증 미완료. LE/BE 와이어 시험과 native host byte order 검증은 다름 |
| Fast DDS/Fast-CDR, Cyclone DDS, OpenDDS | 이전 상호운용 시험 이력 있음, 최신 코어의 Traditional/Modern C++ 전체 교차 검증 별도 |
| RTI Connext DDS | 사용자 결정에 따라 보류 |

## 2. 오프라인 빌드

사내 폐쇄망에 저장소와 사전 설치된 컴파일러/CMake/Ninja(또는 지정 생성기)를 반입한다. CMake 구성 중 정상 제품 타깃은 외부 다운로드를 하지 않는다. `DDS_CDR_BUILD_TESTS`와 `DDS_CDR_BUILD_FASTCDR_INTEROP`는 기본 OFF이다. Fast-CDR 시험을 켜려면 별도로 설치된 정확한 2.3.2 패키지와 `tests/interop/test_fastcdr_interop.cpp`가 필요하다. 72개 파일의 로컬 검증 스냅샷은 선택적인 interop 소스 전체를 포함한 저장소 사본이 아니므로 전체 Git 저장소를 사용한다.

Linux (실제 검증 방식):

```sh
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DDDS_CDR_BUILD_TESTS=ON
cmake --build build-release --parallel 2
ctest --test-dir build-release --output-on-failure --no-tests=error
```

Windows PowerShell의 Visual Studio 2022 예시(실기 미검증):

```powershell
cmake -S . -B build-vs -G "Visual Studio 17 2022" -A x64 -DDDS_CDR_BUILD_TESTS=ON -DCMAKE_CXX_FLAGS="/utf-8"
cmake --build build-vs --config Release --parallel 2
ctest --test-dir build-vs -C Release --output-on-failure --no-tests=error
```

VS2019는 생성기 `Visual Studio 16 2019`로 선택한다. 한국어 주석과 예제의 UTF-8 인코딩 때문에 `/utf-8` 사용을 권장하나, MSVC 실제 `/W4 /WX` 및 `/MD`/`/MDd` 검증은 환경 구축 후 수행한다. 기존 CMake 경고 정책을 임의 변경하지 않는다. 모든 번역 단위의 SIMD 매크로와 아키텍처 옵션을 통일한다. 서로 다른 `detail/UnicodeValidation.h` inline 정의를 한 프로그램에 링크하면 ODR 위반 위험이 있다.

## 3. OBJECT 소비자 연결

소비자 프로젝트의 CMake 예시:

```cmake
cmake_minimum_required(VERSION 3.16)
project(consumer LANGUAGES CXX)
add_subdirectory(dds-cdr)
add_library(my_adapter SHARED adapter.cpp)
target_link_libraries(my_adapter PRIVATE dds_cdr)
target_compile_features(my_adapter PRIVATE cxx_std_17)
```

`dds_cdr`는 PIC 및 hidden visibility가 설정된 OBJECT target이다. 별도 dds_cdr.dll/so를 제공하는 공개 C++ ABI 제품이 아니다. 공개 경계는 소비자가 소유한다. 예를 들어 C API + opaque handle, 호출자 소유 버퍼, 명시적 allocator 정책을 선택할 수 있다. 내부 C++ 객체/예외/STL을 다른 컴파일러나 CRT로 무조건 넘기지 않는다. 이전 Linux DSO 교체 및 OBJECT 외부 소비자 시험은 진단적 증거이지 실제 제품 ABI 인증이 아니다.

## 4. 수신 경계의 권장 순서

1. 수신 샘플 전체 길이 및 수명/소유권을 확인한다. `inspect_encapsulation`으로 명시된 context에 맞는 버전/Endian/Encoding을 검증한다. 지원하지 않는 스키마/피어 정책은 실패 처리한다.
2. 일치하는 CdrBuffer를 생성하거나 재사용한다. idle 상태에서 `set_string_validation(Strict)`와 `configure_decode_budgets` 성공을 확인한다. 원시 레거시 문자열을 Unicode 검증 우회로 사용하지 않는다.
3. `load` 또는 `borrow_input` 후 `read_encapsulation`으로 프레이밍과 payload 경계를 설정한다. 전체 프레이밍과 본문을 원자화하려면 상위 `decode_atomic` 내부에서 프레이밍 및 본문을 읽고 Encapsulation 결과도 staging 또는 지역 객체에 둔다.
4. 스키마를 기준으로 Value/Collection/Aggregate를 호출한다. 성공과 최종 남은 payload를 검사한 후 staging을 publish한다. `false`/예외는 실패로 처리하며 실패한 데이터를 응용 SW에 전달하지 않는다.
5. 차용 메모리의 수명 종료 전 `reset_output` 또는 버퍼 소멸로 참조를 종료한다. 스키마의 실제 메모리/원소 상한 및 재귀 깊이를 별도로 제한한다.

송신은 반대로 스키마 선택, 크기 계산/예약, Encapsulation, 본문 transaction, RTPS 종료 패딩, `exchange_output`을 사용한다. DDS의 Reliability/Security 등은 외부 미들웨어 책임이다.

## 5. 전체 매뉴얼 예제 빌드

Linux에서 저장소 루트 기준(소스 컴파일 예시):

```sh
mkdir -p examples-bin
for src in docs/manual/examples/*.cpp; do
  name=$(basename "$src" .cpp)
  g++ -std=c++17 -O2 -Wall -Wextra -Werror -Iinclude "$src" src/*.cpp -o "examples-bin/$name" || exit 1
  "examples-bin/$name" || exit 1
done
```

최종 검증에서는 Release/sanitizer/Portable로 빌드된 10개 코어 OBJECT와 각각 일관된 컴파일 옵션으로 예제 6개를 연결해 실행한다. 정확한 재현 절차 및 로그는 [최종 검증 자료](../../evidence/doc-final/20261206/README.md) 참조.

## 6. 2차 Adapter 경계

DSS/DynamicType, XTypes, SMART DDS는 각 소비자 저장소가 어댑터를 소유한다. 코어에 공유메모리, 특정 DDS 벤더 또는 제품 타입 의존성을 도입하지 않는다. 기존 DSS 직렬화 포맷/성능 비교, UMAA IDL 기반 64KiB 초과 실제 데이터 end-to-end, 수신 Strict와 staging 강제, 오류 전달, Windows/Linux 및 상호운용 검증이 후속 승인 기준이다. 1차 완료로 이를 자동 승인하지 않는다.
