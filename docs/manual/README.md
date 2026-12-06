# dds-cdr 개발자·사용자 매뉴얼 (작성 중)

기능 기준: `b570d44bf2b3270b06e15e65c5384c793a7332e9`. Linux x86_64에서 검증된 독립 C++17 코어를 설명한다. 완성 매뉴얼이나 제품 적용 승인 문서가 아니다.

## 목차

- [01. 버퍼 저장소와 디코딩 예산](01-buffer-storage.ko.md) — 작성 완료
- [02. 정렬, Endian, 트랜잭션 및 원자적 디코딩](02-buffer-transactions.ko.md) — 작성 완료
- [03. Value 및 Unicode](03-value-unicode.ko.md) — 작성 완료
- [04. Encapsulation 및 XCDR1/2](04-framing-xcdr.ko.md) — 작성 완료
- 05. Collection, Aggregate, Union — 예정
- 06. Size Calculator와 와이어 크기 — 예정
- 07. Windows/Linux 오프라인 빌드 및 소비자 통합 — 예정
- 08. 성능, 회귀시험 및 문제 해결 — 예정

정책: 기존 API/ABI/와이어 로직은 변경하지 않는다. 비신뢰 수신은 Strict를 명시하고 복합 객체 갱신은 staging을 사용한다. Windows, ARM64, native BE, 벤더 및 제품 통합 검증은 별도 관리한다. 관련 계약: [DECODE_CONTRACTS](../integration/DECODE_CONTRACTS.md).
