# 개발 및 인수인계 규칙 (필수)
새 채팅에서는 먼저 AGENTS.md, DEVELOPMENT_STATUS.md, HANDOVER.md를 읽고 현재 브랜치 HEAD와 상태를 확인한 뒤 NEXT 항목부터 실제 개발한다. 이전 채팅이나 ZIP을 필수 전제로 삼지 않는다.
모든 개발 체크포인트는 코드, 시험 코드, 재현 명령, 결과/원본 증거, 채택/기각 사유, 미검증 항목, 다음 작업을 같은 커밋 또는 연속된 명시적 체크포인트 커밋으로 저장한다. DEVELOPMENT_STATUS.md와 HANDOVER.md를 매번 갱신한다. 후보와 완료 판정을 구분하며 로그가 보고와 충돌하면 로그 우선. 빌드 산출물/비밀정보 제외. 원격 HEAD 확인 후 비강제 갱신, [skip ci] 사용, Actions 직접 실행 금지. 커밋 SHA 및 원격 재확인 결과 보고. 미완료 후보는 명시하고 안정 버전으로 홍보하지 않는다.
C++17 Windows/Linux, OMG DDS 표준 우선, 벤더 독립, 오프라인, 필수 외부 의존성 없음. API/ABI 유지 목표. Basic 기본, Strict 버퍼별 선택; 구조/길이/Bound/NUL/overflow/alias/rollback/budget 안전성 유지. 한글/영어 성능 집중, 다른 Unicode 정확성 유지. RTI/유료 자원/외부 공개 금지(별도 승인 전). Claude 대기 금지, Gemini/Claude 제안은 재현 후 채택. 독립 엔진 완료 후 한국어 상세 주석 및 매뉴얼. DSS 실제 기존 엔진 비교 및 UMAA 64KiB 초과 시험은 통합 단계 필수.

## 증거 보존 필수 규칙
각 체크포인트에서 원본 CSV, 빌드/CTest/sanitizer/fuzz 로그, 재현 코드와 명령, 독립 리뷰 원문 및 대응표, 기각 후보 패치와 측정 자료를 저장한다. 중복 ZIP은 Git 이력으로 대체 가능하나 고유 자료는 누락 금지. 원본 SHA256과 저장 경로를 기록하고 원격에서 확인한다. 업로드 불가 시 미반영 목록과 이유를 HANDOVER.md에 명시하고 다음 작업에 포함한다. 요약이나 해시만으로 원본 보관 완료를 주장하지 않는다.

## 2026-12-06 revised owner roadmap
1차 기준 동결. 최신 2차/3차 계획은 docs/PHASE2_3_ARCHITECTURE.md, docs/RTI77_API_MATRIX.md 참조. 공통 framework와 RTI API compatibility는 dds-cdr 상위 별도 모듈; 소비자별 Type/Data Access는 소비자 저장소. 앞선 NEXT보다 최신 DEVELOPMENT_STATUS/HANDOVER 항목 우선. RTI 공식 문서 검토는 허용, 실제 SDK는 확보된 무료 환경에서만, 미검증 명시. [skip ci] 및 기존 증거/리뷰 규칙 유지.
