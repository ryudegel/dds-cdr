# dds-cdr 개발자·사용자 매뉴얼

기능 기준: `b570d44bf2b3270b06e15e65c5384c793a7332e9`. Linux x86_64에서 검증한 독립 C++17 CDR 엔진의 1차 로컬 문서 기준이다. 제품/벤더 전체 적용 인증 문서가 아니다. 소스의 상세 한글 주석과 이 매뉴얼을 함께 참고한다.

## 목차

1. [버퍼 저장소와 디코딩 예산](01-buffer-storage.ko.md)
2. [정렬, Endian, 트랜잭션 및 원자적 디코딩](02-buffer-transactions.ko.md)
3. [Value 및 Unicode](03-value-unicode.ko.md)
4. [Encapsulation 및 XCDR1/2](04-framing-xcdr.ko.md)
5. [Collection, Aggregate, Union 및 Optional](05-collections-aggregates.ko.md)
6. [Size Calculator와 와이어 크기](06-size-calculator.ko.md)
7. [Windows/Linux 오프라인 빌드 및 소비자 통합](07-build-integration.ko.md)
8. [성능, 회귀시험 및 문제 해결](08-verification-troubleshooting.ko.md)

처음 사용하는 개발자는 7장 → 1~2장 → 3~6장 순서로 읽고 실행 예제를 확인한다. 변경 작업은 8장의 재현 방법과 증거 보존 규칙을 따른다.

정책: 검증된 API/ABI/와이어 로직을 유지한다. 비신뢰 수신은 Strict를 명시하고 복합 객체 갱신은 staging을 사용한다. 제품의 스키마/데이터 모델, QoS, 동기화, 네트워크 및 어댑터는 코어 외부 책임이다. 관련 계약: [DECODE_CONTRACTS](../integration/DECODE_CONTRACTS.md). 완료 기준 및 잔여 검증은 [최종 체크포인트](../../evidence/doc-final/20261206/README.md), [개발 현황](../../DEVELOPMENT_STATUS.md), [인수인계](../../HANDOVER.md)를 따른다.
