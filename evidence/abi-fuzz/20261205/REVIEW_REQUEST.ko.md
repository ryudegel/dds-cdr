# dds-cdr 최종 후보 독립 리뷰 요청

기준 생산 소스: d3c7a25f8e92605dbfe1505561ef101f092c1de1 (후속 성능 증거 HEAD 1b9445db8e845be54675d86482f9bbaf56701331). 이번 후보는 tests/fuzz/fuzz_cdr.cpp만 Basic/Strict 양쪽으로 확장했으며 생산 소스 22개는 그대로입니다. source/ 폴더의 SHA256 및 Git blob 목록으로 대상을 확인해 주세요.

## 범위 및 우선순위
- OMG DDS-XTypes 1.3, XCDR1/2, C++17, 양쪽 wire endian, Windows/Linux, 벤더 독립, 필수 외부 의존성 없음.
- Basic은 정상 Unicode 입력 전제, 구조/범위/길이/NUL/Bound/overflow/alias/rollback/budget 유지; Strict는 Unicode encoding 추가 검증. XCDR1 명시적 legacy profile은 별도이며 기본 wire 정책 완화 금지.
- P0/P1 우선: C++17 객체 수명, 메모리 범위, signed/unsigned overflow, 정렬, UTF8 SIMD 경계 및 carry, UTF16 wire LE/BE, fallback, 할당 예외와 rollback, borrowed lifetime 및 external callback 계약, fresh/reused destination publication, decode budget 우회, mutable/optional/union/map/encapsulation normative rules.
- e657c24 이후 변경에 대한 독립 delta review가 핵심. Gemini는 전체 생산 소스 및 시험을 검토하고, Claude는 할당·Unicode SIMD·정책·ABI 변경 파일에 집중 가능. 독립 리뷰를 실제 수행하지 않은 환경은 실행했다고 주장하지 말 것.
- 성능: 기존 ba20a73 대비 Basic large 그룹 중앙값 향상, Strict UTF8은 최초 검증이 다르며 여전히 느림. 원본 성능 자료는 별도 이전 백업. 성능 개선안은 동일 검증 의미와 같은 fixture의 측정 근거 포함.
- Linux Release/ASan+UBSan 39/39 이전 검증, Linux diagnostic DSO e657c24→latest 교체 GCC/Clang 13/13 각각, ABI layout 동일하나 malformed Unicode default 동작 변경. 실제 제품 ABI·Windows·ARM64·native BE·현재 vendor rerun은 미검증. 기존 벤더 기록을 최신 PASS로 해석하지 말 것.
- 이번 libFuzzer 340만 runs, 5 seeds, 16 decoder paths, Basic/Strict 및 owned/borrowed 비교, ASan+UBSan. Coverage 수치는 비율이 아님. 입력 길이 최대 4098, 문자열 bound 128; 큰 데이터 시험을 대체하지 않음.

## 응답 형식
결함 ID / 심각도 / 파일·라인 / 표준 근거 / 최소 재현 코드 또는 반례 / 실제 실행 여부 및 환경 / 수정 제안 / 회귀 및 성능 영향 / 잔여 미검증. 재현하지 못한 가설은 구분. 코드를 자동 수정·공개하거나 외부 전송하지 말고 결과를 보고서로 제공해 주세요. 최종 출시 판정이 아니라 독립 모듈 검토입니다.
