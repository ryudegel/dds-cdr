from pathlib import Path
p=Path(__file__).resolve().parent.parent/'candidate/include/dds/cdr/CdrBuffer.h'
s=p.read_text().replace('현재 CDR 버전(프레이밍 해석에 의해 변경될 수 있음).','생성 시 선택한 CDR 버전. 수신 프레이밍과 일치해야 한다.').replace('현재 와이어 바이트 순서(프레이밍 해석에 의해 변경될 수 있음).','생성 시 선택한 와이어 바이트 순서. 수신 프레이밍과 일치해야 한다.')
p.write_text(s)
