dds-cdr Claude 무료 사용량 절약용 독립 정적 코드 리뷰
원본 SHA: f3ab31ef81dc86513ce0d9da9c8d8fd88d51b704
C++17, Windows/Linux x64, OMG DDS-XTypes 1.3 기반 XCDR1/XCDR2 코어.
이 파일에 포함된 P0 중심 코드만 독립 검토. 최대 5개 실제 영향이 큰 P0/P1 결함만 보고. 정상 코드 설명, 일반 스타일, 반복 요약, 전체 수정 코드, 실행/빌드/벤치마크/벤더 시험 요청 없음.
집중: 메모리 안전성/UB, overflow/범위·정렬, owned/borrowed/alias/lifetime, 중첩 transaction/rollback/예외/외부 상태 publication, malformed input 및 CPU·메모리 budget, mutable union/MU·멤버 경계.
함수별 계약 및 호출관계 확인. 미포함 구현에 의존하면 추측을 확정하지 말 것.
각 결함: P0/P1 | 원본 파일·함수·줄 | 구체 원인 | 최소 재현 조건/입력 | 기대/실제 | 좁은 수정안 | 확신도.
정적 분석과 실제 재현을 구분하고, 재현하지 않았으면 미실행이라고 명시. 근거가 부족하면 추가로 필요한 최소 파일만 요청. 결함 없음이면 검토 범위 내에서만 그렇게 판단. 마지막에 검토하지 못한 범위와 승인 차단 여부를 짧게 작성. 표준 조항은 확실할 때만 인용. 전체 코어 승인이나 제품 적용을 단정하지 말 것.
원본 5개 구현(CdrBuffer, CdrBufferStorage, AggregateCodec, MutableUnionReader, Encapsulation) + 관련 헤더 8개. Xcdr1Codec/Xcdr2Codec/ValueCodec 등 나머지 구현·테스트는 Gemini/GPT 검토 대상이며 이번 Claude 범위 밖. 기존 리뷰 결론 및 결과 미제공. 소스 수정이나 외부 게시 금지.
아래 각 SOURCE 구간은 같은 원본 SHA의 코드이며 경로와 blob SHA를 표시했다. 줄 번호는 각 원본 파일의 첫 줄부터 계산.
