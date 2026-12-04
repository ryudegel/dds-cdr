# dds-cdr 독립 코드 리뷰 요청서

첨부한 스냅샷과 REVIEW_GATE.md를 기준으로 독립 검토해 주세요. 다른 리뷰어의 의견을 전제로 하지 마세요. Git SHA와 CI 실행은 패키지의 REVIEW_EVIDENCE.txt에서 확인할 수 있습니다. 변경 제안은 보류하고 먼저 발견 사항과 근거를 제시해 주세요.

## 우선 검토
1. Classic CDR, XCDR1 및 XCDR2의 실제 바이트. OMG DDS-XTypes 1.3 표/조항/규칙을 정확히 인용하고, 1.4 베타나 벤더 동작과 혼동하지 마세요. 특히 비RTPS Table 39와 RTPS Table 60, Mutable Union, EMHEADER LC 0–7, Bitmask Table 33, XCDR1 PL_CDR 길이와 정렬 원점을 대조해 주세요.
2. XCDR2 비원시 Map Rule 15: 1.3 인쇄본과 DDSXTY14-72/1.4 베타의 count 형식 차이를 구분해 주세요. 빈 Map과 한 원소 Map에 대해 가능한 경우 독립 벤더의 버전, LE/BE 바이트, 양방향 읽기 결과를 제시해 주세요. 확인할 수 없는 항목은 미검증으로 남겨 주세요.
3. Borrowed input 수명, output exchange, alias 검사와 unaligned access, nested Transaction·guard rollback, DecodeBudget 및 정상 실패 시 출력 상태를 모듈 경계에서 확인해 주세요. 사용자 callback 외부 상태와 소유 버퍼 rollback을 구분해 주세요.
4. Primitive bulk의 2/4/8/16바이트 endian 변환, 128 KiB/8 MiB 성능과 64 MiB 합성 시험, 고정 크기 계산 일치, memcpy·할당 횟수를 확인해 주세요. 실제 UMAA와 DynamicType 제품 성능은 이 테스트로 검증된 것으로 간주하지 마세요.
5. 누락된 독립 기준 바이트, 이식성/Windows·native Big Endian, 어댑터 타입 분류, 기존 DSS Optional 및 API/ABI 호환성 우려를 구분해 주세요.

## 결과 형식
각 항목에 심각도(P0–P3), 파일·함수·줄, 근거, 기대값과 실제값, 비위험한 최소 검증 또는 기준 바이트, 권장 회귀시험, 확신도를 적어 주세요. 확인한 결함 / 가설 / 설계상 선택 / 미검증을 나눠 주세요. 시간이 부족하면 표준 번호와 재현 가능한 증거가 있는 항목을 먼저 보고해 주세요.

## 빌드
```sh
cmake -S . -B build -DDDS_CDR_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
별도 성능시험은 Linux에서 build/bench_endian_array, Windows에서 build/Release/bench_endian_array.exe를 실행해 CSV로 기록합니다. CTest 통과와 성능 향상을 구분합니다.

## 추가 검토 범위
- 고정 길이 compact LC0–3, 사전 크기 계산 없는 sized LC4 및 XCDR1 extended PID, schema-selected LC5–7 NEXTINT 재사용의 길이/정렬/실패 롤백을 각각 검토해 주세요. 기존 overload와 신규 opt-in의 wire format 차이를 구분하세요.
- RTPS STRICT 및 IGNORE_UNASSIGNED, counted/non-counted Map, XCDR1 extended Member ID, zero-byte counted collections, transaction depth vs schema depth, direct/indirect output alias와 callback 계약을 검토해 주세요.
- 성능은 bench_bulk_growth 및 bench_sized_member를 동일 compiler/runner와 동일 fixture로 반복하여 raw CSV를 제공하세요. 128B, 128KiB, 8MiB 신규/재사용과 양쪽 wire order를 포함하고, 측정 편차 및 실제 DynamicType/UMAA 미검증을 구분하세요. 최종 소스 SHA와 CI 증빙이 확정되기 전에는 외부 전달하지 않습니다.

## 현재 검토 대상
소스 SHA: `a63ef2346fe0d774dcf7bf5a6c9da665b7915463`. 상세 CI 증빙은 `docs/reviews/REVIEW_EVIDENCE.txt`를 참조하세요. 다른 리뷰어 원문 및 의견은 포함하지 않습니다. 이 요청서는 내부 검토 준비용이며 외부 제출은 소유자의 별도 승인이 필요합니다.
