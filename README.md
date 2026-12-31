# dds-cdr

C++17 CDR / XCDR1 / XCDR2 Core. The `dds_cdr` OBJECT target is linked into its consumer.

## 빌드 선택

기본값은 `DDS_CDR_PORTABLE_ONLY=OFF`이다. 컴파일 대상이 SSE2를 지원하면 Unicode 검사에 사용한다. 바이트 변환에는 지원되는 컴파일러의 내장 함수를 사용한다. 런타임 CPU 탐색이나 별도 명령어 집합 강제 옵션은 없다.

순수 C++17 구현으로 빌드할 때는 다음과 같이 구성한다.

```sh
cmake -S . -B build-portable -DCMAKE_BUILD_TYPE=Release -DDDS_CDR_PORTABLE_ONLY=ON -DDDS_CDR_BUILD_TESTS=ON
cmake --build build-portable --config Release
(cd build-portable && ctest -C Release --output-on-failure)
```

기본 빌드 시험은 별도 디렉터리에서 같은 명령의 옵션을 OFF로 바꿔 실행한다. CMake를 사용하지 않으면 모든 Core 소스와 내부 검증 헤더 소비자에 `DDS_CDR_PORTABLE_ONLY=1`을 정의하고 C++17 모드로 컴파일한다. 이 옵션은 소스에서 전용 헤더와 내장 함수 호출을 제외한다. 컴파일러 자체의 자동 벡터화나 대상 CPU의 기본 명령어 생성을 금지하지 않는다.

두 설정 모두 Basic / Strict 정책과 와이어 형식이 같다. 긴 문자열의 Strict 검증 비용은 빌드 설정에 따라 달라진다. [구현 선택, 시험 결과 및 재현 절차](evidence/portable17/README.md)를 참고한다.
