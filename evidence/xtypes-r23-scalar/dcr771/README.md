# DCR-771 · 고정 레이아웃 네이티브 수신 후보

Core 크기 계산기로 확정한 오프셋에서 동일 엔디언 스칼라를 값으로 읽는다. 필드마다 버퍼를 다시 설정하지 않도록 했으며 비정렬 memcpy, 범위와 Boolean 검사를 유지한다. 프레임, 전체 길이, 예산과 최종 반영은 상위 호출자의 책임이다. 반대 엔디언은 기존 스트림으로 처리한다.

Linux x86_64 GCC 14.2.0. 이 디렉터리에서 sha256sum -c SHA256SUMS로 기록을 확인한다. 재실행은 깨끗한 저장소 루트에서 다음과 같이 한다.

```sh
cp evidence/xtypes-r23-scalar/dcr771/*.sh .
bash verify.sh
```

기능 36종과 ASan/UBSan 7종 통과. LSan 비활성. 병렬 로그 순서는 달라질 수 있다. Windows, 성능과 통합 판정은 XTypes CI에서 별도로 확인한다.
