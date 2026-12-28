# DCR-772 · 네이티브 고정 스칼라 송수신

기존 송신은 필드별로 커서, 정렬, 벡터 확장을 반복했다. ValueCodec::NativeLayout은 원점 0인 본문의 오프셋과 최종 길이를 CdrSizeCalculator로 한 번 계산한다. 네이티브 엔디언을 선택하고 필드 종류와 예산을 검사하는 책임은 호출자에게 있다. 값은 크기 변경 전에 복사한다. 상한 초과 시 원본 유지, 크기 변경 성공 후에는 실패할 수 없는 쓰기만 수행한다. 기존 버퍼의 패딩은 0으로 다시 채운다. 일반 CdrBuffer 동작은 유지한다.

Linux x86_64 GCC 14.2.0. 이 디렉터리에서 sha256sum -c SHA256SUMS로 원본을 확인한다. 재실행은 깨끗한 저장소 루트에서 아래 명령을 사용한다.

```sh
cp evidence/xtypes-r23-scalar/dcr772/*.sh .
bash verify.sh
```

기능 36종과 ASan/UBSan 7종 통과. LSan 비활성. 테스트는 기존 CdrBuffer와 양 버전의 패딩·IEEE 값·Boolean·상한·버퍼 재사용·잘못된 버전을 대조한다. Windows와 소비자 통합, 성능 판정은 XTypes에서 기록한다.
