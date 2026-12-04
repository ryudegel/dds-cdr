# CDR 라이브러리 경량 독립 코드 리뷰 요청 (Claude)

기준 소스: a63ef2346fe0d774dcf7bf5a6c9da665b7915463
언어: C++17. Linux/Windows. 기준: OMG DDS-XTypes 1.3 (formal/2020-02-04).

첨부된 include/와 src/만 정적 코드 리뷰해 주세요. 빌드, 시험 실행, 벤치마크, 오픈소스 다운로드, 소스 수정 및 커밋은 요구하지 않습니다.

1. Classic CDR, XCDR1/XCDR2의 정렬, Padding, Encapsulation, DHEADER/EMHEADER, LC0~7, XCDR1 Parameter Header, Optional/Union/Collection/Map의 표준 위반 여부를 우선 확인해 주세요. 1.3 원문과 이후 정정 또는 벤더 관행을 구분하세요.
2. 경계 검사, 정수 Overflow, Aliasing, 객체 수명, Borrowed Input, Transaction/Rollback 및 출력 데이터 손상 가능성을 코드상 검토해 주세요.
3. P0/P1 결함을 우선, 최대 5개 핵심 발견사항으로 제한해 주세요. 각각 파일/함수/줄, 문제와 근거, 간단한 수정 방향을 적고, 표준 조항이 확실하지 않으면 미확인으로 표시해 주세요. 시험은 수행하지 않았다고 명시하고, 확실한 결함과 의심을 구분해 주세요.

자료는 비공개이며 외부 게시, 저장소 변경, 추가 전송 금지입니다. 결과는 현재 대화에서만 제공해 주세요.
