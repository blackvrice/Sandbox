# 수동 QA 체크리스트

> L7 수동 QA ([13-TESTING](../13-TESTING.md)). 자동 테스트를 대신하지 않습니다. 마일스톤(Phase 완료) 때 수행하고
> 결과를 `DEVELOPMENT_LOG.md`에 "QA: 통과 n / 실패 m (항목)"으로 남깁니다.

## Phase 6 — 창·입력

> **2026-11-30 (ADR-0216):** F2 · F3 · F4 · Ctrl+C/V · Esc · Backspace 의 시험 액션 (`debug.*`) 은 지웠다. 아래 항목은 이력이다 — 지금은
> 제목 줄 (개발자 진단 — `--console` · 개발자 창) 이 마우스 · 키 · 휠 · "글자 입력" · "캡처" 를 보이고, 한글 IME · 클립보드는 게임 UI 글자 칸 ·
> Studio 콘텐츠 편집기에서 확인한다.

렌더러가 아직 없어 **창 제목 줄이 입력 모니터**입니다 (Phase 8 부터는 화면 오버레이). 실행:

```powershell
.\cmake-build-debug\bin\GenesyraClient.exe --console --log-input     # 로그를 보려면 --console (GUI 실행 파일)
```

제목 줄 예: `Genesyra — MainMenu | 1600×900 px ×1.25 | 마우스 412,300 [Left] 더블클릭 Left 휠 +2 | 키 W LeftShift | 글자[F2 켬] "한글" | 캡처[F3 끔]`
단축키: F2 글자 입력(IME) 켜기/끄기 · F3 마우스 캡처 · F4 커서 모양 바꾸기 · Ctrl+C/Ctrl+V 글자 복사·붙여넣기 · Backspace 지우기 ·
Esc 캡처 해제(캡처 중)/글자 지우기 · Ctrl+Q 또는 Alt+F4 종료.

```text
[ ] 창 생성·닫기(X 버튼·Alt+F4·Ctrl+Q)·최소화·복원·최대화. 최소화 중 CPU 사용률이 거의 0
[ ] 리사이즈 중 깨짐·멈춤 없음 (제목 줄 px 값이 놓은 뒤 맞다)
[ ] 다른 DPI 모니터로 이동 시 배율 갱신 (제목 줄 ×1.00 → ×1.50 등, 창의 논리 크기 유지, 글자가 흐릿하지 않다).
    --console 로그에 "DPI 를 켜지 못했습니다" 경고가 없다
[ ] 한글 IME 조합 입력: F2 → 한/영 → "한글" 입력 → 제목 줄에 "한글". 조합 중 글자는 IME 창에 보인다
    (ImGui 텍스트 필드는 Phase 8 에서 다시). F2 로 끈 뒤에는 한글 상태에서도 W·A·S·D 가 키로 잡힌다 (제목 줄 "키 W")
[ ] Alt+Tab 후 키 끈적임 없음 (W 를 누른 채 Alt+Tab → 돌아오면 "키 -")
[ ] 마우스 휠(위·아래, 틸트 휠은 /±n)·가운데 버튼·더블클릭("더블클릭 Left")·X1/X2 버튼
[ ] F3 캡처: 커서가 숨고 창 밖으로 나가지 않는다. --log-input 에 MouseMove Δ 가 계속 나온다. Esc 로 풀린다. Alt+Tab 하면 가둠이 풀린다
[ ] Ctrl+C 로 복사한 글자가 메모장에 붙고, 메모장에서 복사한 한글이 Ctrl+V 로 제목 줄에 붙는다
[ ] 다른 키보드 배열(있다면): AZERTY 에서 W 자리를 누르면 "키 W" (물리 위치, ADR-0017)
```

Wine(Xvfb)에서 미리 확인한 것 (2026-10-06, 클라우드): 키·Shift·F2 글자·클릭·더블클릭·휠·가운데 버튼·F3 Raw Input 상대 이동·
크기 변경·제목 줄(한국어)·Ctrl+Q 종료. DPI·IME 조합·Alt+Tab·최소화는 Wine 으로 확인할 수 없다.

## Phase 7A — D3D12 Clear

```powershell
.\cmake-build-debug\bin\GenesyraClient.exe --console                       # 기본: 하드웨어 GPU, VSync 켬
.\cmake-build-debug\bin\GenesyraClient.exe --console --rhi-debug           # Debug Layer ("그래픽 도구" 설치 필요)
ctest --test-dir cmake-build-debug -L render --output-on-failure             # WARP 기준 이미지 테스트
```

```text
[ ] 창이 회색이 아니라 천천히 색이 바뀌는 어두운 색으로 칠해진다 (30초에 한 바퀴 — 2026-11-30 ADR-0216 부터는 고정 바탕색 RGB 32,34,38). 제목 줄 끝 "D3D12 60 fps VSync 켬"
    (모니터 주사율에 맞는 fps). --console 로그 첫 줄에 GPU 이름 · FL 12_x
[ ] 크기 조절 중·후 깨짐·검은 띠 없음, 최대화·복원 후 정상
[ ] 최소화 → 복원 후 계속 그린다. 최소화 중 CPU·GPU 사용률이 거의 0
[ ] 다른 DPI 모니터로 옮겨도 화면이 창을 꽉 채운다
[ ] --vsync off: fps 가 주사율보다 높다 (찢어짐 허용 지원이면 로그에 "tearing 지원")
[ ] --frames-in-flight 3, --rhi-warp: 같은 화면 (WARP 는 fps 가 낮을 수 있다)
[ ] --rhi-debug 로 1분 돌리고 Ctrl+Q: 끝 로그 "Debug Layer 경고 0 · 오류 0", 제목 줄에 "D3D12 경고" 가 없다
[ ] ctest -L render 통과 (render_tests_warp). 실패하면 cmake-build-debug\tests\render\out_warp 의 actual·diff PNG
```

## Phase 7B — 셰이더 · 파이프라인 (삼각형 · 텍스처)

> **2026-11-30 (ADR-0216):** 클라이언트의 도는 삼각형은 지웠다 — 아래 삼각형 항목은 이력이다. 같은 셰이더 · 파이프라인은 `sbx_render_tests`
> (test_rhi_draw — triangle 기준 이미지) 가 검사한다.

```powershell
# 첫 구성(CLion 의 CMake 다시 불러오기)에서 "DXC 1.9.2609.5 내려받는 중" 이 한 번 보인다 (약 53 MB, .cache\dxc\)
.\cmake-build-debug\bin\GenesyraClient.exe --console
.\cmake-build-debug\bin\GenesyraClient.exe --console --rhi-debug
# ctest 가 PATH 에 없으면 CLion 동봉판: & "$env:LOCALAPPDATA\Programs\CLion\bin\cmake\win\x64\bin\ctest.exe" ...
ctest --test-dir cmake-build-debug -L render --output-on-failure
ctest --test-dir cmake-build-debug -R "unit_render|shader_gen_selftest" --output-on-failure
```

```text
[ ] 구성 로그에 "셰이더: dxc = …\.cache\dxc\1.9.2609.5\build\native\bin\x64\dxc.exe". 두 번째 구성부터는 내려받지 않는다
[ ] 창 가운데에 빨강(위)·초록(왼쪽 아래)·파랑(오른쪽 아래) 꼭짓점의 삼각형이 천천히 반시계로 돈다 (약 12초에 한 바퀴).
    로그 "렌더러 Clear + 삼각형 (Phase 7B)"
[ ] 창을 가로로·세로로 길게 늘려도 삼각형이 찌그러지지 않는다 (가로세로비 보정). 최소화 → 복원 후 계속 돈다
[ ] 삼각형이 안 보이면 뒷면 컬링 = 감기 방향 규약이 틀린 것이다 (FrontFace) — 로그와 함께 알려 주십시오
[ ] --rhi-debug 로 1분: 끝 로그 "Debug Layer 경고 0 · 오류 0"
[ ] ctest -L render 통과: 16케이스, 끝 줄 "파이프라인 객체 0 · 디스크립터 0 · … 오류 6 (예상된 사용 오류 6)" + "render tests OK".
    기준 이미지 4장(triangle · coord_convention · culling_ccw · texture_linear)은 Wine 에서 만들었다 — WARP 에서 실패하면
    cmake-build-debug\tests\render\out_warp 의 *.actual.png · *.diff.png 를 보내 주십시오
```

## Phase 8A — 스프라이트 (8A 의 `--direct-sim` 은 10B 에서 `--world` 로 바뀌었다 — 아래 명령은 바꿔 적었다)

```powershell
.\cmake-build-debug\bin\GenesyraClient.exe --console --world ecosystem_survival
.\cmake-build-debug\bin\GenesyraClient.exe --console --world ecosystem_small --rhi-debug
ctest --test-dir cmake-build-debug -L render --output-on-failure
# fps 는 최적화 빌드로 (CLion 의 Release/RelWithDebInfo 프로필 — 폴더 이름은 프로필마다 다르다)
.\cmake-build-release\bin\GenesyraClient.exe --console --world ecosystem_10k --vsync off
```

```text
[ ] 창에 어두운 녹색 월드 사각형과 풀(초록 덤불) · 토끼(갈색) · 늑대(회색)가 보이고 움직인다. 제목 줄
    "InWorld (Play) | ecosystem_survival tick … · 개체 … · ×1 · 30.0/30 TPS · 틱 … ms | 줌 … px/칸 |
     … fps · 월드 … · 추출 … · 렌더 … ms | D3D12 … fps … · 스프라이트 … · Draw 1"
[ ] Debug 빌드 ecosystem_10k: 시뮬레이션이 실시간을 못 따라가도(TPS < 30) 카메라 이동 · 줌은 부드럽다 (ADR-0021).
    제목 줄의 TPS · 틱 ms · fps 를 적어 주십시오
[ ] 움직임이 끊기지 않는다 (30 TPS 를 렌더 프레임마다 보간) — 144 Hz 모니터에서도 매끄럽다
[ ] WASD/화살표로 이동, 휠로 커서 아래를 기준으로 확대 · 축소, 가운데 버튼으로 끌면 잡은 곳이 커서를 따라온다 (8B 부터 왼쪽은 선택),
    Home 으로 월드 전체 맞춤. 창 크기를 바꿔도 찌그러지지 않는다
[ ] Space 일시정지(제목 줄 "일시정지", 개체가 멈춘다) → . 로 한 틱씩 → Space 로 재개. = / - 로 ×¼ ~ ×8
[ ] Release ecosystem_10k --vsync off: 제목 줄의 fps · TPS · 틱 · 추출 · 렌더 ms 를 적어 주십시오
    (목표 10k 스프라이트 60 FPS 이상, Draw 1~2, 30/30 TPS)
[ ] --rhi-debug 로 1분: 끝 로그 "Debug Layer 경고 0 · 오류 0"
[ ] ctest -L render 통과 (22 케이스 — sprite · batch_1k 기준 이미지는 Wine 에서 만들었다. 실패하면 out_warp 의 PNG)
```

## Phase 8B — 지형 · 격자 · 선택 · 디버그 · GPU 시간

```powershell
.\cmake-build-release\bin\GenesyraClient.exe --console --world ecosystem_survival
.\cmake-build-debug\bin\GenesyraClient.exe --console --world ecosystem_small --rhi-debug
ctest --test-dir cmake-build-debug -L render --output-on-failure
```

```text
[ ] 지형: 풀밭(어두운 초록)에 호수(파랑) · 흙(갈색)이 보인다. 확대(휠)하면 타일마다 밝기가 조금씩 다르다 (결)
[ ] G: 격자 — 확대할수록 타일 선이 진해지고, 32 타일마다 청크 선, 월드 가장자리는 금색 선. 다시 G 로 끈다
[ ] 왼쪽 클릭: 토끼 · 늑대 하나가 노란 상자로 선택되고 제목 줄에 "선택 eco.rabbit #… · 상태 · 에너지 … · 체력 …"
    하늘색 원(감지 반경) · 초록 선(남은 경로)과 × (목표) · 빨강 선(쫓는/피하는 대상) · 흰 화살표(속도)
[ ] 왼쪽 끌기: 노란 박스가 따라오고, 떼면 안에 든 개체가 모두 선택 ("선택 N"). Shift + 클릭으로 하나씩 더하고 빼기
[ ] Space 로 멈춘 뒤 클릭해도 바로 자세한 상태가 나온다. V: 원 · 경로 선을 끄고 켠다. Esc: 선택 해제
[ ] 선택한 개체가 죽으면 상자가 사라진다 (선택 수가 줄어든다)
[ ] 제목 줄 끝 "GPU … ms (지형 · 스프라이트 · 격자 · 선)" — 실제 GPU 에서 수치를 적어 주십시오 (Release, ecosystem_10k)
[ ] --rhi-debug 로 1분 (격자 켜고 선택한 채): "Debug Layer 경고 0 · 오류 0"
[ ] ctest -L render 통과 (26 케이스 — terrain · overlay 기준 이미지는 Wine 에서 만들었다. 실패하면 out_warp 의 PNG)
```

## Phase 8C — ImGui 패널

```powershell
.\cmake-build-release\bin\GenesyraClient.exe --console --world ecosystem_10k --vsync off
.\cmake-build-debug\bin\GenesyraClient.exe --console --world ecosystem_small --rhi-debug
.\cmake-build-release\bin\GenesyraClient.exe --console            (메뉴 — 월드 없이 패널만)
ctest --test-dir cmake-build-debug -L render --output-on-failure
```

```text
[ ] 왼쪽 위 "시뮬레이션", 오른쪽 위 "통계" 창이 한글(맑은 고딕)로 보인다. 콘솔에 "ImGui 1.92.9b (docking) · 폰트 malgun.ttf …"
    (--font C:/Windows/Fonts/gulim.ttc 처럼 다른 폰트도 된다. 없는 파일이면 경고 후 맑은 고딕 → 영문 폰트)
[ ] 시뮬레이션 창: tick 이 오르고, TPS 가 30 근처. 일시정지 버튼 = Space, "한 틱" = . (멈췄을 때만), - / + = 속도
[ ] 격자 · 자세히 체크 = G · V 와 같다 (키로 바꾸면 체크도 바뀐다). "월드 맞춤" = Home
[ ] 개체를 클릭하면 시뮬레이션 창 아래에 선택 설명 + "선택 해제" 버튼
[ ] 통계 창: fps 그래프가 움직이고, CPU(월드 · 추출 · 렌더) · GPU 패스(… · UI) · Draw · 디바이스 수치가 나온다
    UI GPU 시간을 적어 주십시오 (Release, ecosystem_10k)
[ ] 패널 위에서 클릭 · 끌기 · 휠: 월드가 선택되거나 움직이지 않는다 (I1). 패널 밖으로 나가면 다시 된다
[ ] 패널 제목 줄을 끌어 옮길 수 있다. 창 크기를 바꿔도 패널이 깨지지 않는다
[ ] F1: 패널을 숨기고 다시 보인다. 숨긴 동안 클릭은 모두 월드로 간다
[ ] 통계 창 "ImGui 데모" → 데모 창. 글자 칸(Widgets > Text Input)에 한글 입력(조합 중 글자 포함)이 되고,
    글자 칸에 있는 동안 WASD · Space 가 게임으로 가지 않는다. Ctrl+C / Ctrl+V 가 Windows 클립보드와 오간다
[ ] 데모 창의 크기 조절 모서리 · 글자 칸 위에서 커서 모양이 바뀐다
[ ] 메뉴(월드 없음)에서도 패널이 그려지고 "월드 없음" 이 나온다
[ ] --no-ui: 패널이 없고 8B 와 같이 동작한다
[ ] --rhi-debug 로 1분 (패널 · 데모 창 켜고): "Debug Layer 경고 0 · 오류 0", 끝 로그 살아 있는 텍스처 0
[ ] ctest -L render 통과 (28 케이스 — imgui_basic 기준 이미지는 Wine 에서 만들었다. 실패하면 out_warp 의 PNG)
```

## Phase 8 — 렌더러

```text
[ ] 리사이즈·최소화 후 렌더 복구, 디바이스 제거 없음
[ ] VSync on/off, frames-in-flight 2/3 전환
[ ] 카메라 팬·줌이 부드럽다 (60 FPS 이상)
[ ] --rhi-debug 실행 시 Debug Layer 경고 0
[ ] PIX 캡처 1회 성공
```

## Phase 9 — 네트워크 서버 · 접속 (화면 없음)

PowerShell 창 두 개. 실행 파일은 `cmake-build-release\bin` (Debug 도 된다).

```powershell
# 창 1: 서버 (혼자 시험할 때는 admin — 일시정지 · 속도는 admin 부터)
.\GenesyraServer.exe --world ecosystem_small --default-role admin
# 창 2: 접속 · 명령
.\sbx_net_probe.exe --pause --step 30 --resume --speed 2 --create 0,0 --seconds 3
.\sbx_net_probe.exe --name "두번째" --seconds 2
ctest --test-dir cmake-build-debug -R "server|net" --output-on-failure
```

```text
[ ] 서버: "listening udp *:7777 world ecosystem_small workers N". Windows 방화벽 창이 뜨면 "개인 네트워크" 허용
[ ] probe: "서버 콘텐츠(eco)를 읽어 다시 접속합니다" 뒤 "접속 client #1 role admin world ecosystem_small tick …"
[ ] 명령 결과 5 줄이 모두 "수락", CreateEntity 에 netId. 서버 통계 줄: 개체 수 · 틱 ms · 30 TPS 안팎 · 속도 x2
[ ] 서버 창: "들어옴: probe (#1, admin)" · "나감: probe (#1) — 상대가 끊음" 이 한글로
[ ] 서버를 --default-role editor 로 다시 띄우고 probe --pause: "거절 PermissionDenied — editor 역할은 PauseSimulation …", 종료 코드 3
[ ] probe 를 계속 붙여 둔 채(--seconds 30) 서버 창에서 Ctrl+C: probe 에 "서버가 끊었습니다: 서버 종료", 서버는 마지막 해시 줄을 찍고 끝
[ ] 서버 없이 probe: 약 10 초 뒤 "접속 실패: 127.0.0.1:7777 (…)", 종료 코드 1
[ ] (선택) 다른 PC 에서 --connect <서버 IP>:7777 — 같은 결과. 암호화가 없으니 LAN 에서만
[ ] (선택) 세이브 폴더로: GenesyraServer --world <세이브 폴더> — 일시정지 상태로 저장된 월드면 probe --resume 으로 진행
[ ] ctest -R "server|net" 통과 (net_server_probe_smoke 는 UDP 47791 을 쓴다)
```

## Phase 10A — 복제 (화면 없음 — 그리기는 10B)

Phase 9 의 창 두 개 그대로. **먼저 다시 빌드** (`cmake --build cmake-build-debug` 또는 CLion Build All) — 옛 실행 파일이면
새 테스트가 0 개로 돌다가 이제는 실패로 나온다.

```powershell
.\GenesyraServer.exe --world ecosystem_small --default-role admin
.\sbx_net_probe.exe --seconds 3
.\GenesyraServer.exe --world ecosystem_10k --snapshot-kbps 0      # 제한 없음 (같은 PC)
.\sbx_net_probe.exe --seconds 5
ctest --test-dir cmake-build-debug -R "net|unit_network" --output-on-failure
```

```text
[ ] probe 끝 무렵 "복제 개체 N · 스냅숏 M (다시 맞춤 0) · 지형 청크 C · 받은 X KB" — N 이 서버 통계 줄의 개체 수와 같거나 가깝다
    (ecosystem_small: 지형 청크 4)
[ ] ecosystem_10k 기본 예산(256 KB/s)에서는 5 초 안에 N 이 10k 에 못 미칠 수 있다 (예산 round-robin — 정상). --snapshot-kbps 0 이면 거의 다 온다
[ ] 서버 끝 줄 (Ctrl+C) 에 "replication X ms" — 10k 제한 없음에서 수 ms
[ ] ctest -R net_convergence 통과 (수 초)
```

## Phase 10B — GenesyraClient 가 서버의 복제본을 그린다 (싱글플레이 · 접속)

**먼저 다시 빌드.** `--direct-sim` 은 없어졌다 — 싱글플레이는 `--world`, 서버 접속은 `--connect`.

```powershell
# 싱글플레이 (같은 프로세스의 서버)
.\cmake-build-release\bin\GenesyraClient.exe --console --world ecosystem_survival
.\cmake-build-release\bin\GenesyraClient.exe --console --world ecosystem_10k --vsync off
# 두 창: 서버 + 클라이언트 (혼자 시험이면 admin — 일시정지 · 속도는 admin 부터)
.\cmake-build-release\bin\GenesyraServer.exe --world ecosystem_survival --default-role admin
.\cmake-build-release\bin\GenesyraClient.exe --console --connect 127.0.0.1:7777 --name 철수
ctest --test-dir cmake-build-debug --output-on-failure
```

```text
[ ] --world: 8A ~ 8C 와 같은 월드 · 패널이 보이고, 왼쪽 아래 "네트워크" 패널에 "로컬 서버 (같은 프로세스)" · 역할 owner ·
    스냅숏 수가 오른다 · 보간 지연 100 ms. 개체 움직임이 매끄럽다 (15 Hz 스냅숏 사이를 보간 — 144 Hz 모니터에서도)
[ ] Space 일시정지 · . 한 틱 · = / - 속도 (서버 명령) — 제목 줄 · 패널에 바로 보인다. ×8 에서도 네트워크 패널의 받은 KB/s 가
    ×1 과 크게 다르지 않다 (스냅숏은 초당 15 번)
[ ] 클릭 선택: 노란 상자 + 제목 줄 "선택 eco.rabbit #… · 상태 · 에너지 …", 잠시 뒤 감지 반경 원 · 경로 · 대상 선
    (서버가 InspectResult 로 준다). Space 로 멈춘 뒤에도 같다
[ ] Release ecosystem_10k --vsync off: fps 와 통계 패널의 추출 ms, 네트워크 패널의 "적용 ms" 를 적어 주십시오
    (15 Hz 로 스냅숏을 적용하는 프레임이 튈 수 있다 — 14-PERFORMANCE 7.10)
[ ] --connect: 콘솔에 "서버 콘텐츠(eco)를 읽어 다시 접속합니다" 뒤 월드가 보인다. 네트워크 패널: 서버 127.0.0.1:7777 · 역할
    admin · RTT 수 ms. 서버 창에 "들어옴: 철수 (#1, admin)" — 한글 이름이 깨지지 않는다
[ ] 서버를 --default-role editor 로 다시 띄우고 Space: 네트워크 패널 "거절된 명령 1" · "PauseSimulation 거절: …"
[ ] 서버 창에서 Ctrl+C: 클라이언트가 "서버와 연결이 끊겼습니다 …" 로그를 남기고 닫힌다 (종료 코드 1)
[ ] 없는 서버(--connect 127.0.0.1:7999): 약 10 초 뒤 같은 식으로 끝난다
[ ] ctest 전부 통과 (client_local_world_headless 포함)
```

## Phase 11 — 관심 영역 · 다시 접속

**먼저 다시 빌드** (프로토콜 4 — 서버 · 클라이언트를 같이).

```powershell
.\cmake-build-release\bin\GenesyraClient.exe --console --world ecosystem_10k --vsync off
.\cmake-build-release\bin\GenesyraServer.exe --world ecosystem_10k --default-role admin
.\cmake-build-release\bin\GenesyraClient.exe --console --connect 127.0.0.1:7777 --name 철수
# sbx_bench 는 기본으로 빌드되지 않는다 (SBX_BUILD_BENCH=OFF) — CLion: Settings → Build, Execution, Deployment → CMake →
# Release 프로필의 CMake options 에 -DSBX_BUILD_BENCH=ON 을 더하고 Reload → sbx_bench 를 빌드
.\cmake-build-release\bin\sbx_bench.exe --only net.
ctest --test-dir cmake-build-debug --output-on-failure
```

```text
[ ] --world ecosystem_10k: 네트워크 패널 "관심 영역" 이 처음(Home 맞춤 — 월드 전체가 보인다)에는 "월드 전체",
    휠로 확대하면 "청크 x0..x1 × y0..y1" 로 바뀐다. 확대한 채 WASD 로 움직여도 화면 가장자리에 개체가 비어 보이지 않는다
    (1 청크 여유). 통계 패널의 개체 수가 줄고 네트워크 패널의 적용 ms 가 10B 보다 작다 — 값을 적어 주십시오
[ ] 확대한 채 멀리 갔다가 돌아오면 지형이 바로 보인다 (클라이언트가 들고 있다), 개체는 잠깐 뒤에 (다시 받는다)
[ ] 확대한 채 개체 하나를 선택하고 카메라를 멀리 옮겼다가 Home 으로 돌아와도 선택이 그대로 (선택한 개체는 늘 받는다)
[ ] --connect ecosystem_10k 를 확대해서 볼 때 받은 KB/s 가 256 보다 확실히 작고 화면 안 개체가 매끄럽다 (10A 는 4k 가 넘으면
    따라오는 데 몇 초 걸렸다)
[ ] 다시 접속: 리소스 모니터(resmon) → CPU → GenesyraServer.exe 오른쪽 클릭 "프로세스 일시 중단" 30 초 (ENet 무응답 15 초 뒤 끊긴다) →
    클라이언트 로그 "서버와 연결이 끊겼습니다 — 다시 접속합니다", 화면은 멈춘 채 남고 제목 줄 "다시 접속 중 N 초".
    "프로세스 다시 시작" → 클라이언트 "다시 접속했습니다 … (#1)" (같은 번호), 서버 "다시 들어옴: 철수 (#1, admin)".
    네트워크 패널 "다시 접속 1 번"
[ ] 서버를 일시 중단한 채 60 초 넘게 두면 클라이언트가 "… 60 초 동안 다시 접속하지 못했습니다" 로 끝난다 (종료 코드 1)
[ ] 서버 창 Ctrl+C 는 10B 처럼 바로 끝난다 (다시 접속하지 않는다)
[ ] sbx_bench --only net. 끝의 net.snapshot · net.late_join 줄을 붙여 주십시오 (Release)
```

## Phase 12A — 에디터 툴 (배치 · 이동 · 지형 · 지우기)

**먼저 다시 빌드.** 툴은 숫자 키 1 선택 · 2 이동 · 3 배치 · 4 지형 · 5 지우기. 오른쪽 아래 "편집" 패널에서 Prefab · 머티리얼 ·
브러시를 고른다 (F1 로 숨김).

```powershell
.\cmake-build-release\bin\GenesyraClient.exe --console --world ecosystem_survival
# 두 창 (원격 편집 — 기본 역할 editor 는 편집 가능, 일시정지 · 속도는 admin)
.\cmake-build-release\bin\GenesyraServer.exe --world ecosystem_survival
.\cmake-build-release\bin\GenesyraClient.exe --console --connect 127.0.0.1:7777 --name 철수
ctest --test-dir cmake-build-debug --output-on-failure
```

```text
[ ] 제목 줄 끝에 "툴 선택". 왼쪽 클릭 · 끌기 선택은 이전(8B)과 같다
[ ] 3 (배치): 패널에 Prefab 목록 (eco.grass · eco.rabbit · eco.wolf), 거르기 칸에 "wolf" → 하나만. 클릭한 자리에 바로 생긴다.
    누른 채 끌면 2 칸마다 하나씩. "격자 맞춤" 을 켜면 칸 가운데
[ ] 2 (이동): 개체를 끌면 끄는 동안 따라오고, 놓으면 그 자리에 남는다 (되돌아가며 깜빡이지 않는다). 여러 개 선택 후 하나를 끌면 함께
[ ] 4 (지형): 커서에 브러시 원. 왼쪽으로 끌면 고른 머티리얼로 칠해지고 (빨리 끌어도 끊기지 않는다), 오른쪽으로 끌면 바탕(풀)으로.
    반지름 슬라이더 · 원/사각형
[ ] 5 (지우기): 클릭 = 그 개체, 끌기 = 빨간 박스 안 전부. 아무 툴에서나 Delete = 선택 지우기, Esc = 끌기 취소 → 선택 해제
[ ] 패널 아래 "명령 N · 수락 N · 거절 0"
[ ] 원격(--connect, 역할 editor): 위 동작이 같고 두 번째 클라이언트를 띄우면 서로의 편집이 보인다. 서버를 --default-role player
    로 띄우면 배치가 거절되고 패널에 빨간 사유 (권한)
[ ] 숫자 키는 글자 입력 칸(패널의 거르기)에 쓰는 동안 툴을 바꾸지 않는다
```

## Phase 12B — 인스펙터 · 목록 · 되돌리기

**먼저 다시 빌드** (프로토콜 5 — 서버 · 클라이언트를 같이). 화면에 "인스펙터"(오른쪽 아래, 편집 패널 왼쪽) · "목록"(왼쪽) 패널이
새로 생긴다.

```powershell
.\cmake-build-release\bin\GenesyraClient.exe --console --world ecosystem_survival
```

```text
[ ] Space 로 일시정지 후 토끼 하나를 클릭: 인스펙터에 "eco.rabbit #N" 과 core.transform · life.energy … 그리고 "(서버)" 가 붙은
    core.movement · life.age · ai.sensor … 가 보인다
[ ] core.movement 의 maxSpeed 를 끌어서 5 로 → 놓는 순간 서버로 (편집 패널 "명령 1 · 수락 1"), 잠시 뒤 값이 5 로 남는다.
    재개(Space)하면 그 토끼만 빨리 달린다
[ ] Ctrl+Z → maxSpeed 가 2.5 로 돌아온다. Ctrl+Y → 다시 5. 편집 패널의 단추에 "되돌리기 core.movement.maxSpeed"
[ ] 토끼 셋을 Shift 로 고르고 life.energy 의 value 를 바꾸면 셋 다 바뀐다 (Ctrl+Z 한 번에 셋 다 돌아온다)
[ ] 3(배치)으로 끌어서 여러 마리 → Ctrl+Z 한 번에 그 끌기 전부가 사라진다. 4(지형) 붓질 → Ctrl+Z 로 원래 지형
[ ] 개체를 Delete 로 지우고 Ctrl+Z → 같은 자리에 같은 종류로 돌아온다 (번호는 새 것). 그 전에 옮긴 것도 Ctrl+Z 로 이어서 되돌려진다
[ ] 풀(eco.grass)을 골라 "컴포넌트 더하기…" → core.movement 가 인스펙터에 생긴다 ("(서버)"), "컴포넌트 빼기" → 사라진다
    (둘 다 Ctrl+Z 로 되돌려진다)
[ ] 목록: 거르기 칸에 "wolf" → 늑대만, 두 번 클릭 → 카메라가 그 늑대로. F → 선택한 개체들의 가운데로
[ ] 원격(--connect, 역할 editor)에서도 위가 같다. --default-role player 면 인스펙터 편집이 거절되고 되돌리기 기록에 남지 않는다
```

## Phase 12C — 역할 · 접속자 · 콘텐츠 편집

**먼저 다시 빌드** (프로토콜 6 — 서버 · 클라이언트를 같이). "접속자" 패널(위, 목록 오른쪽)이 새로 생기고, "편집" 패널에
"콘텐츠 창" 단추가 생긴다.

```powershell
.\cmake-build-release\bin\GenesyraClient.exe --console --world ecosystem_survival
```

```text
[ ] "접속자" 에 "player #1 (나) — owner (주인)" 한 줄
[ ] "편집" 패널 → "콘텐츠 창": 규칙(Rule) 목록에 eco.rabbit_grazes · eco.rabbit_finishes_grass · eco.wolf_eats_rabbit
[ ] eco.rabbit_grazes 를 골라 JSON 의 첫 효과 "value": 15 를 40 으로 → "검사" = "문제 없음" → "적용" → 목록의 이름 앞에 "●",
    위에 "월드 오버레이", 요약 줄은 그대로. 토끼가 풀을 먹으면 에너지가 크게 오른다 (인스펙터 life.energy)
[ ] "target" 의 태그를 "dragon" 으로 바꾸고 "검사" → 빨간 줄 "overlay/rules/eco.rabbit_grazes.json:…: 오류 V7 …", "적용" 해도
    보내지 않는다
[ ] Ctrl+Z → 이름 앞 "●" 가 사라지고 15 로. Ctrl+Y → 다시 40. "팩 값으로" 도 같은 결과
[ ] 행동(Behavior) → eco.herbivore: "상태 4 · 전이 7" 을 펼치면 wander ◀ 처음 · seek_food · eat · flee 와 전이들
[ ] "새 id" 에 eco.fox → "새 항목"(Prefab 탭) → 틀의 JSON 에 "name": "여우" 와 eco.rabbit 의 components 를 붙여 넣고 "적용" →
    배치(3) 의 Prefab 목록에 eco.fox 가 생기고 놓을 수 있다
```

원격 — 서버 하나 · 클라이언트 둘 (같은 PC 면 창 둘):

```powershell
.\cmake-build-release\bin\GenesyraServer.exe --world ecosystem_survival --default-role player --owner-key 비밀
.\cmake-build-release\bin\GenesyraClient.exe --console --connect 127.0.0.1:7777 --name 주인 --owner-key 비밀
.\cmake-build-release\bin\GenesyraClient.exe --console --connect 127.0.0.1:7777 --name 손님
```

```text
[ ] 둘 다 "접속자" 에 주인 (owner) · 손님 (player). 손님 창: "편집" 패널은 "선택 (1)" 만 + "보기만", 숫자 2 를 누르면 "지금 역할로는
    이동 툴을 쓸 수 없습니다", "시뮬레이션" 의 일시정지 · 속도 단추가 흐리고 "admin 부터", 인스펙터는 "보기만"
[ ] 주인 창의 "접속자" 에서 손님의 콤보 → editor: 손님 창에 이동 · 배치 · 지형 · 지우기 툴이 나타나고 편집할 수 있다
[ ] 주인이 콘텐츠 창에서 규칙을 바꾸면 손님 창의 같은 규칙에도 "●" 와 새 값 (늦게 들어온 클라이언트도)
[ ] 손님 창을 닫았다 다시 열어도(60 초 안 · 같은 창의 다시 접속은 11 처럼) 역할이 유지된다. 손님이 나가면 주인의 표에서 빠진다
[ ] --owner-key 를 틀리게 주면 "서버가 거절했습니다: 핸드셰이크 오류 — 주인 열쇠가 다릅니다"
[ ] 콘텐츠를 바꾼 뒤 서버를 저장 · 로드할 수 있게 되면 (12D) 오버레이가 남는다 — 지금은 세이브 폴더로 시작한 서버에서
    overlay/ 폴더가 읽힌다 (12D 에서 UI)
```

## Phase 12D — 세이브 · 불러오기 · 리플레이 ("월드" 패널)

**먼저 다시 빌드** (프로토콜 7 — 서버 · 클라이언트를 같이). "월드" 패널(접속자 아래, 처음엔 접혀 있다 — 제목 줄
"월드 — 보통"을 눌러 펼친다)이 새로 생긴다. 세이브 · 리플레이는 작업 폴더의 `saves\` 에 (`--saves <폴더>` 로 바꾼다).

```powershell
.\cmake-build-release\bin\GenesyraClient.exe --console --world ecosystem_survival
```

```text
[ ] "월드 — 보통" 제목 줄을 눌러 펼친다: "보통 · 월드 #0", 이름 칸 quicksave, "저장된 세이브 · 리플레이가 없습니다"
[ ] 개체 몇 개를 배치하고 Ctrl+S → 패널 아래 "저장 'quicksave': tick … · 엔티티 …", 목록에 "quicksave · tick … · 개체 …",
    탐색기에 saves\quicksave\world.json
[ ] 배치한 개체를 지우고 목록에서 quicksave 를 골라 "불러오기" → 지운 개체가 돌아오고 "월드 #1", 편집 패널의 되돌리기가 비고
    "서버 월드가 바뀌어 되돌리기 기록을 비웠습니다"
[ ] 이름을 rec1 로 바꾸고 "기록 시작" → 상태 "기록 중 'rec1' — N call" (1 초마다), 몇 가지 편집 · 일시정지 편집 · 속도 바꾸기 →
    "기록 끝" → 목록에 "[리플레이] rec1". 기록 · 재생 중에는 접어도 제목 줄에 상태가 보인다
[ ] rec1 을 골라 "재생" → 기록을 시작한 순간으로 돌아가 같은 편집이 다시 일어난다. 상태 "재생 'rec1' a/b call · 해시 n 일치 · ×1"
[ ] 재생 중 Space = 멈춤(상태에 "멈춤"), . = 한 call, = = 빠르게. 배치 · 이동을 해 보면 "리플레이 재생 중에는 편집할 수 없습니다"
[ ] 끝나면 "리플레이 재생 'rec1': 재생 끝 — … call, 해시 n개 일치", 월드는 일시정지 — Space 로 이어서 돌고 편집된다
[ ] 이름 칸에 "a b" 처럼 공백 · 한글을 넣으면 저장 · 기록 단추가 흐려진다
```

원격 — 서버 하나 · 클라이언트 둘:

```powershell
.\cmake-build-release\bin\GenesyraServer.exe --world ecosystem_survival --owner-key 비밀 --saves D:\sbx_saves
.\cmake-build-release\bin\GenesyraClient.exe --console --connect 127.0.0.1:7777 --name 주인 --owner-key 비밀
.\cmake-build-release\bin\GenesyraClient.exe --console --connect 127.0.0.1:7777 --name 손님
```

```text
[ ] 손님(editor) 창: "월드" 패널의 목록은 보이지만 저장 · 불러오기 · 기록 · 재생 단추가 흐리다. Ctrl+S = "저장 'quicksave' 거절:
    editor 역할로는 저장 요청을 할 수 없습니다 (admin 부터)"
[ ] 주인이 저장 → 손님의 목록에도 (새로고침) 보인다. 주인이 불러오기 → 두 창 모두 그 세이브로 바뀌고 "월드 #1"
[ ] 주인이 기록 → 재생: 두 창이 같은 재생을 본다. 손님이 편집하면 거절. 끝나면 두 창 모두 마지막 줄에 "해시 n개 일치"
[ ] 기록 중에 서버 창에서 Ctrl+C → 로그 "서버를 멈추며 리플레이를 썼습니다: …", D:\sbx_saves\<이름>\replay.sbxr 가 생긴다
```

## Phase 13A — Vulkan 백엔드 (Windows 에서 먼저)

**먼저** `render\stub\StubRenderDevice.cpp` 를 지운다 (백엔드 팩토리가 대신한다 — 빌드에 들어가지 않는다). 평소 구성(D3D12 만)은
그대로다:

```powershell
.\cmake-build-debug\bin\GenesyraClient.exe --version          # "render D3D12"
ctest --test-dir cmake-build-debug -L render --output-on-failure   # render_tests_warp (--rhi dx12)
```

Vulkan 을 함께: CLion 프로필의 CMake options 에 `-DSBX_ENABLE_VULKAN=ON` 을 더해 다시 불러오고 빌드한다 (Vulkan SDK 는 필요 없다 —
로더 vulkan-1.dll 은 GPU 드라이버에 있다. Validation 레이어를 보려면 Vulkan SDK 를 설치한다 — 없으면 경고 후 계속).

```powershell
.\cmake-build-debug\bin\GenesyraClient.exe --version          # "render D3D12 (+Vulkan)"
.\cmake-build-debug\bin\sbx_render_tests.exe --rhi vulkan --debug
.\cmake-build-release\bin\GenesyraClient.exe --console --rhi vulkan --world ecosystem_survival
.\cmake-build-release\bin\GenesyraClient.exe --console --rhi dx12 --world ecosystem_survival
```

```text
[ ] sbx_render_tests --rhi vulkan: 첫 줄 "Vulkan · <GPU 이름>", 끝에 "render tests OK" (D3D12 와 같은 기준 이미지). SDK 가 있으면
    "Debug Layer 켬" 이고 경고 0 · 오류 = 예상 8. 실패하면 render_test_output\ 의 actual · diff PNG
[ ] --rhi vulkan 창: 로그 "Vulkan 1.x.y: <GPU 이름>" · "스왑체인 W×H BGRA8Unorm · 이미지 3 · VSync 켬 · present mode FIFO",
    제목 줄 "Vulkan 60 fps VSync 켬" (주사율). 지형 · 스프라이트 · 격자 · 패널이 --rhi dx12 창과 같은 모습 (스크린샷 둘을 견준다)
[ ] 크기 조절 · 최대화 · 복원 · 최소화 → 복원 후 계속 그린다 (검은 띠 · 늘어짐 없음, 로그에 오류 없음)
[ ] --vsync off: 로그 present mode MAILBOX 또는 IMMEDIATE, fps 가 주사율보다 높다
[ ] --rhi-debug (SDK 설치 시) 로 1분 돌리고 Ctrl+Q: 끝 로그 "Debug Layer 경고 0 · 오류 0", 제목 줄에 "Vulkan 경고" 가 없다
[ ] 제목 줄 끝 GPU 시간(지형 · 스프라이트 · 격자 · 선)이 D3D12 와 비슷한 크기로 나온다 (타임스탬프)
[ ] GenesyraClient --rhi metal · --rhi opengl → 잘못된 인자 (종료 코드 2), SBX_ENABLE_VULKAN=OFF 빌드의 --rhi vulkan 도 같다
```

## Phase 13B — Linux X11 창 (실제 데스크톱)

Linux PC (Ubuntu 24.04 등, X11 세션 또는 Wayland 세션의 Xwayland). 준비:

```bash
sudo apt install clang-19 ninja-build cmake python3 libx11-dev libxi-dev libvulkan1 mesa-vulkan-drivers \
                 vulkan-validationlayers fonts-noto-cjk xvfb
# 내장 셰이더(그리기)는 dxc 가 필요하다 — Vulkan SDK 의 dxc 를 PATH 에 두거나 -D SBX_DXC=<dxc>
cmake --preset linux-clang -D CMAKE_CXX_COMPILER=clang++-19
cmake --build --preset linux-clang-debug && ctest --preset linux-clang-debug
./build/linux-clang/bin/Debug/GenesyraClient --version                  # "window X11, render Vulkan"
./build/linux-clang/bin/Debug/GenesyraClient --world ecosystem_survival
```

```text
[ ] 로그 "X11 창 1600×900 px, 배율 … · 입력기 있음 · XInput2 있음", "Vulkan 1.x: <GPU 이름>", "스왑체인 … present mode FIFO".
    작업 표시줄 · Alt+Tab 에 "Genesyra" (한글 제목 줄이 깨지지 않는다)
[ ] 지형 · 스프라이트 · 패널 · 한글 글자가 Windows 와 같은 모습. 휠 확대 · 가운데 끌기 · WASD · 클릭 · 박스 선택
[ ] 창 크기 조절 · 최대화 · 복원 · 최소화 → 복원 후 계속 그린다 (검은 띠 · 늘어짐 없음). 최소화 중 CPU 가 거의 0
[ ] 창의 닫기 단추 → 정상 종료 ("GenesyraClient 끝: … state Shutdown"). Ctrl+Q 도
[ ] 한글 입력기(ibus-hangul 또는 fcitx5-hangul)를 켠 채: "목록" 의 거르기 칸 · "콘텐츠" 창에 한글을 친다 — 조합 창은 입력기의
    것이 뜨고, 확정된 글자만 칸에 들어간다. 칸 밖에서는 W A S D 가 입력기로 가지 않고 카메라가 움직인다 (한/영 상태와 무관)
[ ] Ctrl+C 로 칸의 글을 복사 → 다른 프로그램(텍스트 편집기)에 붙여넣기, 반대로 다른 프로그램에서 복사 → Ctrl+V
[ ] --no-render --log-input: F3 캡처 → 커서가 사라지고 창 밖으로 나가지 않으며 마우스를 움직이면 MouseMove Δ (가속 없음),
    Esc 로 풀림. 캡처 중 Alt+Tab → 다른 창에서 커서가 보인다, 돌아오면 다시 잡힌다
[ ] --log-input: 키를 누르고 있으면 KeyDown 반복(repeat), 떼면 KeyUp 하나. 두 번 클릭 = ×2, 뒤로 · 앞으로 버튼 = X1 · X2,
    가로 휠(터치패드) = MouseWheel x
[ ] 배율 125 % · 200 % 데스크톱(Xft.dpi): 로그의 배율이 맞고 UI 가 그만큼 크다
[ ] --rhi-debug 로 1분 돌리고 Ctrl+Q: "Debug Layer 경고 0 · 오류 0"
```

## Phase 13C — Linux Wayland 창 (실제 데스크톱)

Wayland 세션 (GNOME · KDE Plasma · sway 중 하나 이상). 준비 (13B 의 패키지 +):

```bash
sudo apt install libwayland-dev wayland-protocols libxkbcommon-dev libdecor-0-dev libdecor-0-plugin-1-cairo weston
cmake --preset linux-clang -D CMAKE_CXX_COMPILER=clang++-19
cmake --build --preset linux-clang-debug && ctest --preset linux-clang-debug   # platform_wayland · client_wayland_world_smoke
./build/linux-clang/bin/Debug/GenesyraClient --version                  # "window Wayland · X11, render Vulkan"
./build/linux-clang/bin/Debug/GenesyraClient --world ecosystem_survival   # Wayland 세션이면 Wayland 창
./build/linux-clang/bin/Debug/GenesyraClient --world ecosystem_survival --platform x11   # 같은 세션에서 Xwayland
```

```text
[ ] 로그 "Wayland 창 1600×900 (논리) · 배율 … · libdecor · 입력기 있음 · 상대 이동 있음", "창 Wayland". GNOME 에서는 libdecor
    틀(제목 · 최소화 · 최대화 · 닫기)이 보이고, KDE · sway 에서는 서버 틀. 한글 제목이 깨지지 않는다
[ ] 지형 · 스프라이트 · 패널 · 한글 글자. 휠 확대 · 가운데 끌기 · WASD · 클릭 · 박스 선택 (X11 창과 같은 느낌)
[ ] 틀을 끌어 옮기기 · 모서리로 크기 조절 · 최대화 → 복원 (원래 크기로 돌아온다) · 최소화 → 복원 후 계속 그린다.
    제목 줄 · 단추를 누른 것이 게임 클릭으로 새지 않는다 (--log-input 에 MouseButtonDown 이 없다)
[ ] 닫기 단추 → 정상 종료 ("state Shutdown"). Ctrl+Q 도
[ ] 배율 200 % 출력: 로그 배율 2, 글자가 흐리지 않다 (Xwayland 로 띄운 --platform x11 과 비교). 다른 배율의 모니터로
    옮기면 배율 · 크기가 바뀐다 (ContentScaleChanged). 분수 배율(125 %)은 [계획] — 가장 가까운 정수로 그리고 서버가 줄인다
[ ] 한글 입력기(ibus-hangul · fcitx5-hangul, Wayland 의 text-input-v3)를 켠 채: "목록" 거르기 칸 · "콘텐츠" 창에 한글 —
    확정 글자만 들어간다. 칸 밖에서는 WASD 가 카메라로. 미국 국제 배열(us intl)에서 ' 다음 e = é
[ ] Ctrl+C → 다른 Wayland 프로그램(gedit · kate)에 붙여넣기, 반대로 그쪽에서 복사 → Ctrl+V. Xwayland 프로그램과도
[ ] --no-render --log-input: F3 캡처 → 커서가 사라지고 제자리에 묶이며 MouseMove 의 위치는 그대로 · Δ 만 바뀐다. Esc 로 풀림.
    캡처 중 Alt+Tab → 다른 창에서 커서가 보이고, 돌아오면 다시 잡힌다
[ ] --log-input: 키를 누르고 있으면 KeyDown 반복 (데스크톱 설정의 반복 지연 · 속도를 따른다), 떼면 KeyUp 하나. Shift 만
    누르고 있으면 반복 없음. 두 번 클릭 = ×2, 뒤로 · 앞으로 = X1 · X2, 터치패드 두 손가락 스크롤 = 부드러운 MouseWheel
[ ] WAYLAND_DISPLAY 를 틀린 이름으로: --platform auto 는 경고 후 X11, --platform wayland 는 종료 코드 1
[ ] --rhi-debug 로 1분 돌리고 Ctrl+Q: Validation 경고 0
```

## Phase 14B — macOS Cocoa 창 (Mac, 처음 빌드)

이 코드는 macOS 에서 한 번도 빌드 · 실행되지 않았다 (ADR-0036). Apple Silicon Mac, macOS 13 이상. 준비:

```bash
xcode-select --install          # Command Line Tools (Apple Clang)
brew install cmake ninja
cmake --preset macos && cmake --build --preset macos-debug && ctest --preset macos-debug   # platform_cocoa 포함
./build/macos/bin/Debug/GenesyraClient --version                   # "window Cocoa, render Metal" (14C 부터)
./build/macos/bin/Debug/GenesyraClient --world ecosystem_small --log-input
```

```text
[ ] 빌드 오류 · 경고가 있으면 로그 전체를 보고 (컴파일러 · 링커 메시지 그대로)
[ ] ctest 전부 통과 — 특히 platform_cocoa 의 케이스 수가 0 이 아니다 (화면 없는 세션이면 건너뛴 메시지)
[ ] 로그 "Cocoa 창 1600×900 (논리) · 배율 2.00 · 3200×1800 px" (Retina). Dock 에 아이콘, ⌘Tab 으로 오간다
[ ] 창이 그려진다 (Metal — 아래 14C). 제목 줄에 한글 제목, 크기 조절 · 최소화 · 복원 · 다른 배율 모니터로 옮기기 →
    --log-input 에 Resized · ContentScaleChanged
[ ] 닫기 단추 · ⌘Q → "CloseRequested" 후 정상 종료 (state Shutdown — 강제 종료가 아니다)
[ ] --log-input: 키를 누르면 KeyDown(Key 이름 = 물리 위치 — 두벌식에서도 W 자리는 W), 누르고 있으면 repeat, 떼면 KeyUp.
    왼쪽 · 오른쪽 Shift · ⌘ · ⌥ · ⌃ 가 각각 Left/Right 로, Caps Lock 은 누를 때마다 KeyDown + KeyUp. ⌘ 를 누른 채 A 를 떼도
    KeyUp A 가 나온다
[ ] F2 (글자 입력): 영문 · 한글(두벌식) 입력 → TextInput 이 확정 글자만 (조합 중 글자는 화면에 안 보인다 — [계획]).
    F2 를 다시 누르면 WASD 가 글자가 아니라 키로만
[ ] 클릭 · 두 번 클릭(×2) · 오른쪽 · 가운데 · 뒤로/앞으로 버튼 (X1/X2), 트랙패드 두 손가락 스크롤 = 부드러운 MouseWheel,
    마우스 휠 위 = +
[ ] F3 캡처: 커서가 사라지고 창 밖으로 나가지 않으며 MouseMove 의 위치는 그대로 · Δ 만. Esc 로 풀림. 캡처 중 ⌘Tab → 다른
    앱에서 커서가 보이고 돌아오면 다시 잡힌다
[ ] F4 커서 모양 바꾸기, Ctrl+C/V (다른 앱과 클립보드)
```

## Phase 14C — Metal 백엔드 (Mac, 처음 실행)

이 코드도 macOS 에서 한 번도 빌드 · 실행되지 않았다 (ADR-0037). 14B 의 준비에 더해 내장 셰이더(MSL)를 쓰려면 dxc 가 PATH 에
있어야 한다 (Vulkan SDK for macOS 를 설치하면 `dxc` 가 들어 있다 — 없으면 구성 메시지 "셰이더: dxc 가 PATH 에 없어", 그때는
지우기만 한다). 통과하면 16-ROADMAP 의 Phase 14 를 ✅ 로 바꾼다.

```bash
cmake --preset macos && cmake --build --preset macos-debug
ctest --preset macos-debug -R render_tests_metal --output-on-failure      # Metal 3 GPU 가 아니면 "Not Run" (건너뜀)
./build/macos/bin/Debug/sbx_render_tests --rhi metal --debug             # 케이스 수 · "render tests OK" · 끝 줄 누수 0 · 오류 0
./build/macos/bin/Debug/GenesyraClient --world ecosystem_small --rhi-debug
```

```text
[ ] 구성 로그에 "셰이더" 경고가 없다 (dxc · MSL 켬). 빌드 오류 · 경고가 있으면 로그 전체를 보고
[ ] render_tests_metal 통과 — 실패하면 out_metal/ 의 *.actual.png · *.diff.png 와 콘솔 전체를 보고.
    MTL_DEBUG_LAYER 가 멈추면(assert) 그 메시지 그대로 (어느 setVertex* · draw* 인지가 나온다)
[ ] 시작 로그 "Metal: <GPU 이름> · 작업 메모리 … MB · 프레임 2 · API 검증 켬", "스왑체인 3200×1800 BGRA8Unorm · drawable 3"
[ ] 월드가 Windows(D3D12) · Linux(Vulkan) 와 같은 모양: 지형 · 스프라이트 · 격자 · 선택 상자 · ImGui 패널 (위아래 · 좌우가
    뒤집히지 않는다, 반투명 패널 색이 같다). 제목 줄 "Metal 60 fps VSync 켬"
[ ] 창 크기 조절 · 최소화 · 복원 · 다른 배율 모니터로 옮기기: 늘어나거나 흐려지지 않는다 (drawableSize = 픽셀)
[ ] --vsync off: fps 가 오른다. --frames-in-flight 3: 시작 로그 "drawable 3", 끊김 없음
[ ] 1분 돌리고 ⌘Q: 종료 로그에 "해제되지 않은" 경고 없음, debug 오류 0 (제목 줄 · 패널의 "Metal 경고 0 오류 0")
[ ] (Intel · AMD Mac 이 있으면) 같은 항목 — Metal 3 가 아닌 GPU 는 "Metal 3 를 지원하지 않습니다" 후 렌더러 없이 창만
```

## Phase 10~12 — 네트워크·에디터

```text
[ ] 두 PC(LAN) 접속, 한쪽 편집이 다른 쪽에 0.5초 내 반영
[ ] 서버 재시작 없이 클라이언트 재접속 (토큰) — Phase 11 위 항목
[ ] Observer 역할에서 편집 UI 비활성 + 서버 거절
[ ] Undo/Redo 10단계, 다른 사용자 편집과 섞였을 때 경고
[ ] 저장 → 서버 재시작 → 로드 → 동일 상태 (12D: 서버를 켠 채 "월드" 패널로도)
[ ] 리플레이 재생이 라이브와 같아 보인다 (12D 위 항목)
```

## Phase 13·14 — 이식

```text
[ ] (13B) Linux X11 창에서 GenesyraClient — 위 13A 항목을 Linux 에서 (실제 GPU · lavapipe)
[ ] 같은 세이브를 Windows/Linux/macOS 에서 열었을 때 같은 화면 구성
[ ] Linux X11·Wayland 각각 입력·리사이즈
[ ] macOS Retina 배율, 메뉴 바, Cmd 단축키
```

## v0.7 M4-T1 — 게임 UI 문자열이 로케일로 바뀐다

```text
GenesyraClient --world samples/rabbit_guard [--locale en] → F1 (도구 패널 감춤)
[x] --locale en: "Rabbits - · Score 0" · Feed · Set trap · ? · "Pick a rabbit and feed it — set traps near wolves" (2026-11-09,
    Windows 11 · GTX 1660 SUPER · D3D12, 커밋은 DEVELOPMENT_LOG v0.7 M4-T1 (1))
[x] --locale 없음 (OS ko-KR): "토끼 - · 점수 0" · 먹이 주기 · 덫 놓기 · ? · 한국어 도움말
[x] (M4-T1 (2)) 행동 이름을 "@eco.hud.feed" · "@eco.hud.trap" 로 바꾼 복사본 + --locale en → "행동" 패널 "[Q] Feed" · "[E] Set trap"
    (2026-11-09)
[ ] Linux · macOS 에서 OS 로케일 (LANG · CFLocale [계획])
[ ] (M4-T2 (1)) --locale en --width 1000 — 도움말이 글꼴을 줄여 띠 안에 든다 (ImGui 글꼴로 — 시험은 고정 재기)
[x] (M4-T2 (2)) 로그 "폰트 malgun.ttf + segoeui.ttf + seguisym.ttf", en 도움말 끝에 😀 · Ω 를 넣은 복사본 → "게임 UI 글자 U+1F600 '😀'
    가 어느 폰트에도 없다 — U+25A1 '□' 로" 한 번 (Ω 는 사슬에 있다) (2026-11-09, --headless --console)
[ ] (M4-T2 (2)) 창에서 □ 가 보인다 · Linux · macOS 의 OS 묶음
[ ] (M4-T3) "키" 패널 — 바꾸기 · Esc 취소 · 겹침 노랑 · 저장 뒤 다시 시작해도 남는다 · 모두 기본값 (창 — 시험은 헤드리스)
[ ] (M4-T4) --game-ui-scale 0.75 · 2 — HUD 가 줄고 는다, 버튼 클릭 자리가 맞다 (높은 DPI 와 함께)
[ ] (NG-06 (1)) checkbox · toggle · slider 를 마우스 · Tab · 방향 · Space 로 — 포커스 고리 · 끄는 slider · 흐린 disabled (창)
[ ] (NG-06 (2)) textinput 에 한글 IME 로 쓰기 — 조합 창 (OS 의 자리 — 캐럿 자리는 [계획]) · 확정 글자만 들어감 · 캐럿 · 밀기 ·
    multiline 줄 바꿈 · Esc 뒤 게임 키 (Windows · X11 · Wayland 창)
[ ] (NG-06 (3)) dropdown 목록이 다른 HUD · 메뉴 위에 보이고 화면 아래에서는 위로 열린다, tabs 머리 칸 · 밑줄 (창)
[ ] (NG-06 (3b)) scroll 을 휠 · Tab 으로 — 막대 손잡이 자리, 가려진 자식이 잘린다, 휠이 카메라를 확대하지 않는다 (창 · 터치패드)
[ ] (v0.8 M6-T1) 창에서 --world 없이 열면 Studio 홈 — 폴더 · id 를 쳐서 새 프로젝트 (1 분 안 — 28 G1) · 열기 · 최근 (다시 시작해도 남는다 · 빼기 ·
    없어진 폴더는 흐림) · 오류 있는 프로젝트는 문제를 보이고 열지 않는다
[ ] (v0.8 M6-T3) 창의 "빌드" 창 — 검사 · 빌드 (빌드 중에도 화면 · 틱이 돈다) · 프로필 고르기 · 보고 (경고 노랑 · 오류 빨강) · 패키지를
    다른 폴더 · 빈 캐시의 GenesyraClient --world 로 연다
[ ] (v0.8 M6-T7) 창에서 프로젝트를 편집하다 작업 관리자로 끝낸다 → 다시 열면 "복구" 창 (시각 · tick) → [복구] 가 worlds/recovered-<n> 을
    연다 · [버리기] 는 다시 묻지 않는다, 큰 월드 (수만 개체) 의 자동 저장이 화면을 얼마나 멈추나
[ ] (v0.8 M6-T6) 창에서 패널을 옮기고 · 크기를 바꾸고 · 서로 도킹한 뒤 끝내고 다시 열면 같은 배치, "레이아웃" 창에서 이름으로 저장 ·
    고르기 · 기본 배치로 (도킹이 풀리고 처음 자리), DPI 가 다른 모니터에서 다시 열기, --safe-mode 는 배치를 저장하지 않는다
[ ] (v0.8 ST-06-9) 프로젝트의 "테스트" 창 — 클라이언트 2 · 지연 100 · 손실 5 % → [시작] 으로 창 둘이 뜨고 서로의 움직임이 늦게 · 끊기며
    보인다 → [모두 끝내기] 로 셋 다 닫힌다 · Studio 를 닫아도 닫힌다 · 작업 관리자로 Studio 를 끝내도 남지 않는다 (Job)
[ ] (v0.8 M5-T1) 창으로 GenesyraClient --replay <프로젝트>/worlds/<기록> — 재생이 보이고 끝나면 일시정지된 월드에 남는다, "월드" 창의 재생
    멈춤 · 속도 · 한 call 씩 · (M5-T2) 타임라인을 끌어 놓으면 그 자리 (뒤로도 같은 그림) · 긴 기록에서 뒤로 탐색이 몇 초 걸리나
[x] (v0.8 UI-1 — 증거 한 줄: qa/QA-EVIDENCE) 창 1366×768 (Windows · D3D12) — 메뉴 · 툴바 · 상태 막대 · 왼쪽 목록 · 오른쪽 인스펙터/편집 · 아래 도크 · 가운데 월드 · 모드
    띠가 보이고, 월드에서 끌어 고른 35 개가 목록 · 인스펙터 ("eco.grass #3 외 34") 와 같다. 끝내면 default.ini 에 도킹 11 창 (2026-11-10)
[ ] (v0.8 UI-1) 1920×1080 · 배율 125 / 150 / 200 % (client.json uiScale 또는 OS 배율) — 툴바 · 메뉴가 잘리지 않는가, 패널 최소 크기
[ ] (v0.8 UI-1) 다시 열면 같은 도킹 · 보기 › 배치 (scene · scripting · play) · 기본 배치로 · 개발자 창 켜고 끄기 · 촘촘한 간격 · 플레이 중 노란
    테두리 · 툴바 단추가 툴 단축키 (1 ~ 5) 와 같은 상태 · 메뉴 위에서 클릭이 월드로 새지 않는다
[ ] (v0.8 UI-2) 창으로 --world 없이 열기 — 홈 (위 막대 · 사이드바 · 카드), 검색, 카드 ⋯ 메뉴 · 카드 클릭으로 열기, 새 프로젝트 세 단계 (gameId 를 틀리게
    쓰면 빨간 안내 · 다음이 꺼짐) → 만들고 열기 → 워크스페이스, 예제 복사해서 시작, 비정상 종료 뒤 카드의 "복구 가능" 과 열 때 복구 창,
    1366×768 에서 카드가 한 줄 · 두 줄로 바뀌는가 (2026-11-10 실행은 다른 전체 화면 창 때문에 화면 캡처를 하지 못했다)
[ ] (v0.8 UI-3) 콘솔에 빌드 · 저장 · 테스트 세션 결과가 오고 경고 · 오류 색, 거르기 · 지우기 · 복사 (붙여 넣어 확인), 목록 오른쪽 클릭 → 지우기 ·
    Ctrl+Z 로 되살림, 툴바 툴 단추와 1 ~ 5 키 · 편집 창의 "툴:" 이 같다, 작업 표시줄의 창 제목이 프로젝트 이름
[ ] (v0.9 NG-05) 창으로 Studio 콘텐츠 창의 스크립트 칸 · 이름 칸에서 한글 조합 — 조합 창 · 후보 창이 글자 칸의 커서 자리에 (Windows
    한국어 IME · macOS 두벌식), 조합 중에는 글자가 문서에 들어가지 않고 확정에 들어가는가, 오류 발췌의 ^ 가 한글 줄에서 그 열을 가리키는가
[ ] (v0.9 M6-T8) 창으로 콘텐츠 창 › 스크립트 — 줄 번호, 오류를 쓰고 멈추면 0.3 초 뒤 물결 밑줄 · 줄 점 · 아래 목록 (누르면 그 줄로),
    "ctx." 를 치면 팝업 (↑ ↓ · Enter · Tab 넣기 · Esc 닫기 — 고친 것은 남는다), 계속 치면 줄어드는 후보, Ctrl+Space, 마우스를 멈추면 서명 ·
    주석 · 오류 툴팁, 긴 파일에서 커서를 따라 스크롤, 한글 IME 조합 창이 커서 자리 (125 / 150 % 배율)
[ ] (v0.9 ST-06-8) 창으로 스크립트 편집기에서 F12 (다른 파일의 함수 → 그 파일이 열린다) · Shift+F12 (참조 목록 → 누르면 그 자리) · F2 (이름 바꾸기 →
    이 파일은 바로, 다른 파일은 ✎ — 열어 [적용] · [저장]) · Ctrl+Z 로 이름 바꾸기 되돌리기 · Ctrl+. (없는 이름 → import · 철자) · 문장 처음에서
    "for" → forquery 스니펫 (들여쓰기), 다른 스크립트로 옮겨도 고친 글이 남는가 (macOS 는 Cmd+.)
[ ] (v0.9 ST-06-7) 창으로 테스트 플레이를 --record 로 기록 → 보기 › 스크립트 디버거 → 기록 열기, 콘텐츠 창의 스크립트 줄 번호 칸을 눌러
    중단점 (빨간 점) → 시작 → 멈춘 줄이 편집기에 칠해지고 스택 · 지역 · 감시가 보이는가, 한 줄 · 들어가기 · 나가기 · 계속, [편집기에서 보기],
    logpoint 글, 끝의 "해시 기록 일치", 처음부터 (중단점 그대로), 한글 이름 기록, 125 / 150 % 배율
[ ] (v0.9 M6-T8 조각 3) 창으로 [저장 (팩 파일)] — CRLF 팩 파일에 줄을 더해 저장한 뒤 git diff 가 더한 줄만 (줄 끝 그대로), 메모장으로 그 파일을
    고친 뒤 저장하면 [덮어쓰기] 를 묻는가, 오류가 있으면 [오류가 있어도 저장], 머리 줄 "팩 파일과 같음 · 다름", 설치한 패키지 파일은 거절,
    Studio 를 다시 열면 저장한 글
[ ] (v0.8 ST-06-2) 창으로 Ctrl+Shift+P → 팔레트 (찾기 · ↑ ↓ · Enter · Esc · 다른 곳 누르면 닫힘 · 끈 명령 흐림), Ctrl+N · Ctrl+O (홈) · Ctrl+B ·
    F5 · Shift+F5 가 실행되고 글자 칸에 쓰는 중에는 실행되지 않는다, 도움말 › 단축키 표, 보기 › 밝은 · 고대비 테마로 홈 · 워크스페이스 ·
    콘솔 · 인스펙터가 읽히는가 (125 / 150 %), 다시 켜도 테마가 남는가
[ ] (v0.10 ST-06-4) 창으로 보기 › UI 디자이너 — tictactoe 복사본의 hud.json: 계층에서 고르기 · 위로 · 아래로 · 지우기, 라이브러리로 button ·
    text 더하기, 미리보기에서 눌러 고르고 끌어 옮기기 (해상도 넷 · 배율), 노드 JSON 을 고쳐 [적용] (자식 그대로), 오류를 만들면 [저장] 이
    거절, 저장 뒤 테스트 플레이에서 HUD · 버튼 · 메뉴가 바뀐 대로 보이고 버튼이 신호를 보낸다 (125 / 150 % 배율)
[ ] (v0.10 ST-06-3) 창으로 보기 › 에셋 — 썸네일 · 거르기 · [가져오기] (id 없는 PNG), 고른 에셋의 참조 목록, [옮기기] 뒤 게임 그림 그대로 ·
    materials.json 의 경로가 바뀜, 참조가 있는 에셋 [지우기] 는 확인을 묻고 .sandbox/trash 로, PNG 를 그림판으로 고친 뒤 [다시 읽기] 로
    월드 그림이 바뀌는가, 에셋을 UI 디자이너의 image 노드에 끌어다 놓기 → 머티리얼이 생기고 미리보기 · 게임에 그 그림
[ ] (v0.11 NG-19) 창으로 GenesyraClient --world samples/orbs — W · A · S · D 로 구슬이 움직이고 (물리 앞 스크립트), 구슬 둘레의 노란 원
    (onRender — 줌을 바꿔도 같은 두께), 동전에 닿으면 사라지며 소리 · 벽돌에 부딪히면 다른 소리, 셋을 모으면 승리 화면
[ ] (v0.11 NG-17) 소리 — 세 OS (Windows waveOut · macOS AudioQueue · Linux ALSA) 에서 창으로 게임을 열면 로그 "오디오: <장치> · 48000 Hz ·
    2 채널", 팩 sounds.json 의 소리가 client.playSound 에 맞춰 들리는가 (버스 볼륨 · 끊김 · 지연 약 60 ms), 장치를 빼고 열면 "열지 못했다" 경고 뒤
    소리 없이 계속, --no-audio · --headless 는 장치를 열지 않는다 (OS · 장치 · 결과를 QA-EVIDENCE 에)
[ ] (v0.10 NG-18) 창으로 같은 흐름 — 홈 › 새 프로젝트 (board 템플릿) → UI 디자이너로 [기권] 버튼 (on.click 신호) → 콘텐츠 창에서 신호 표 ·
    rules.ts 고치기 → Ctrl+S → F5 테스트 플레이에서 칸을 누르고 [기권] → 패배 화면 → 빌드 창에서 패키지 → 다른 폴더 · 빈 캐시의
    GenesyraClient --play 로 같은 결과 (걸린 시간 · 막힌 곳을 QA-EVIDENCE 에)
[ ] (APP-C-05) 창으로 GenesyraClient (인자 없음 · --play <패키지> · --world ecosystem_small) — 진단 창 (시뮬레이션 · 통계 · 네트워크) 이 없고
    F 키 · 메뉴로도 열리지 않는다, Player 홈 뒤 배경은 고정 색 (색이 흐르는 데모 없음). 자동 시험은 끝 보고 "ImGui 창:" (player_mode)
[ ] (v0.8 NG-03) 창으로 GenesyraClient --play <패키지> — Studio 창 없이 게임 · 제목 "… — Genesyra Player", --player 의 최근 게임 카드 · 빼기,
    망가진 파일의 오류 화면 (제목 · 할 일 · 자세히) · [보고 묶음 만들기] 경로 · [다른 게임 열기]
[ ] (v0.13 ST-08-2) 창으로 프로젝트를 처음 열면 (studio.json 없음) 목록 · 인스펙터 · 편집 · 콘솔 · 에셋만 — 빌드 · 테스트 · 월드 · 게임 창이 없다,
    모든 도킹 창의 탭에 X → 누르면 닫히고 보기 메뉴에서 다시 켜진다, 끝내고 다시 열면 닫은 창은 닫힌 채 (작업 공간 배치 .guidock — ADR-0290), 보기 › 배치
    play 는 게임 · 월드 · 콘솔 · 테스트 · scene 은 다시 기본 창 (증거를 QA-EVIDENCE 에)
[ ] (v0.13 ST-08-3) 창으로 프로젝트를 열면 왼쪽 아래 "프로젝트" 창 — 폴더 트리 (assets · content · worlds …, .sandbox · build 없음), 찾기 칸,
    폴더 오른쪽 클릭 › 새 폴더 · 이름 바꾸기 (F2) · 복제 · 휴지통으로 (Delete — 확인 창, .sandbox/trash 에 남음), PNG 를 다른 폴더로 끌어 놓기 뒤
    게임 그림 그대로 · materials.json 경로가 바뀜, 쓰는 곳이 있는 PNG 휴지통은 거절 메시지, 한글 이름은 거절 메시지, PNG 두 번 클릭 = 에셋 창
[ ] (v0.13 ST-08-4) 창으로 프로젝트 창의 content/<팩>/scripts/*.ts 두 번 클릭 → 콘텐츠 창의 스크립트 편집기에 그 파일, 팩 폴더 오른쪽 클릭 ›
    새 스크립트 (또는 [+ 스크립트]) → 이름 → 틀이 열리고 파일이 생김 (프로젝트 창에 보임), 글을 고치고 편집기에 초점인 채 Ctrl+S → 파일이 바뀌고
    월드 저장은 일어나지 않음 (콘솔), [적용 (오버레이)] 뒤 지금 월드에서 그 시스템이 돈다, 대문자 · '-' 이름은 거절 메시지
[ ] (v0.13 ST-08-5) 창으로 프로젝트 창 (또는 에셋 창) 의 PNG 를 월드의 빈 곳에 끌어 놓기 — 끄는 동안 "월드에 놓으면 …" 풍선, 놓은 칸에 그 그림의
    개체 (색 사각형이 아니라 그림), 편집 창의 Prefab 목록에 "<팩>.<이름>" (Sprites), Ctrl+Z 로 개체가 사라짐, Ctrl+S 뒤 끝내고 다시 열면 그대로,
    창 위 (목록 · 인스펙터) 에 놓으면 개체가 생기지 않음, 같은 PNG 를 다시 놓으면 Prefab 이 늘지 않음
[ ] (v0.13 ST-08-6) 창으로 개체를 고르고 인스펙터의 값 (예: 속도) 을 바꾼 뒤 › Prefab 으로 만들기 — 제안 id (… _variant), 틀린 id 는 [만들기] 가 꺼지고
    이유, 만들면 제목이 새 Prefab · "Prefab 과 다름" 표시가 사라짐, 편집 창 Prefab 목록에 새 것 → 배치하면 같은 값 · 같은 그림, Ctrl+Z 한 번에
    잇기 · Prefab 이 함께 돌아감, 콘텐츠 창 [저장 (팩 파일)] 로 팩에 남기기
[ ] (v0.13 M7-T2) 창으로 GenesyraClient --world samples/hud_guard — 위 막대 (게임 상태 · 점수 · 먹이 · 덫 · 밤 · 낮 · ?) 와 왼쪽 아래 상자가 겹치거나
    잘리지 않음, 시작 뒤 "게임 Running", 토끼를 고르면 기운 막대 · "기운 n / 최대" 가 움직임, 먹이 버튼 (또는 Q) 뒤 "마지막 행동" 글, 밤 · 낮
    버튼으로 색만 바뀜, ? 로 도움말 접기, --locale en 으로 영어, 끝나면 "게임 Finished" (증거를 QA-EVIDENCE 에)
[ ] (NG-06 (4)) 실제 Xbox 패드 — 연결 · 끊김 로그, 십자 · 스틱 · A · B · LB · RB 로 HUD · 메뉴 조작, 스틱 죽은 영역, 두 패드, 다른 창에
    포커스가 있을 때 무시 (Windows — 패드가 없어 시험은 가짜 소스)
```

## v0.7 M3-T3 — 게임 UI (HUD) 가 게임 화면에 보인다

```text
GenesyraClient --world samples/rabbit_guard → F1 (도구 패널 감춤)
[x] 위쪽 띠: 그림 자리 · "토끼 - · 점수 -" · 기운 막대 · 먹이 주기 · 덫 놓기 · ? · 도움말 (2026-11-04, Windows 11 · GTX 1660 SUPER ·
    D3D12, 커밋은 DEVELOPMENT_LOG v0.7 M3-T3)
[x] ? 를 누르면 도움말이 사라지고 다시 누르면 보인다
[x] 먹이 주기 → PlayerAction 이 간다 (Lobby 라 서버가 "게임이 진행 중일 때만" 으로 거절 — 서버 판정 그대로)
[ ] 창 크기 바꾸기 · 높은 DPI 배율에서 띠가 늘고 글자 크기가 맞다
[ ] 도구 패널을 켠 채 HUD 버튼 위 ImGui 창 — 도구가 클릭을 가져간다
```
