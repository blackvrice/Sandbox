# ADR-0295. 오디오 (믹서 · WAV 디코더 · 출력 장치) 를 Sonoryta 바이너리 패키지로 — 유일한 길, 옛 구현 삭제

- 상태: **Accepted** · 날짜: 2026-12-10
- 관련: [ADR-0153](0153-audio-output-own-mixer-os-devices-sounds-json.md) (자체 믹서 · OS 장치 · sounds.json — 이 결정이 그 구현을 바꾼다),
  [ADR-0292](0292-axiontela-foundation-package.md) (Axiontela — 같은 방식: 고정 판 · SHA-256 · 바이너리), [ADR-0293](0293-nexoryta-network-package.md) ·
  [ADR-0294](0294-serivexa-binary-codec-package.md) (같은 모양의 SDK 연결), [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md) (Windows 만 CI),
  문서 [07-PLATFORM](../07-PLATFORM.md) 7장, [15-BUILD](../15-BUILD.md) 5.5

## 맥락

ADR-0153 의 오디오 출력은 이 저장소 안의 세 조각이었다: `foundation/audio/WavDecoder` (WAV → f32), `platform/audio/MixerAudioBackend`
(한 뮤텍스로 지키는 소프트웨어 믹서 — 장치 스레드가 메인 스레드와 같은 잠금을 잡는다), OS 장치 (`WaveOutDevice` · `AudioQueueDevice` ·
`AlsaDevice` · `NoAudioDevice` — 지연 약 60 ms, WASAPI · AUHAL 은 [계획]). 모두 게임과 무관한 범용 코드다.
이를 독립 오디오 SDK [Sonoryta](https://github.com/blackvrice/Sonoryta) 로 옮겼다. Sonoryta v0.1.0 (2026-12-10 릴리스, Axiontela 0.1.0 위) 은
잠금 없는 엔진 (SPSC 명령 큐 · 미리 할당한 목소리 · 오디오 스레드는 할당 · 잠금 없음 — 할당 세기 시험), 리샘플 · 버스 · 마스터 리미터 ·
WAV 디코더 (PCM 8 · 16 · 24 · 32 · float 32/64 · EXTENSIBLE, 퍼징), Windows WASAPI (공유 모드 · 기본 장치 따라가기 · 장치가 빠지면 다시 열기) 를 갖는다.

## 결정

1. **Sonoryta 가 유일한 구현이다.** WavDecoder · MixerAudioBackend · IAudioDevice 와 네 장치 구현을 지운다. `platform/common/Audio.hpp`
   (IAudioBackend · SoundHandle · VoiceId · AudioBus · PlayParams · SoundAsset · AudioDesc) 는 그대로 — 호출하는 코드 (GameApp · PackSounds ·
   스크립트 소리 · 시험) 는 백엔드를 만드는 한 곳 (GameLaunch) 과 디코드 한 곳 (PackSounds) 만 바뀐다. NullAudioBackend 는 남는다 (헤드리스 · CI).
2. **어댑터** `platform/audio/SonorytaAudioBackend` (pimpl — Sonoryta 헤더는 .cpp 에서만) 가 Genesyra 계약을 맞춘다:
   버스 4 개 (Master = 엔진 마스터 볼륨, Sfx · Ambient · Ui = Sonoryta 버스), 볼륨 0..1 로 자르기 · NaN 은 0, positional 의 패닝
   (리스너와의 x 차이 / kAudioPanRange) · 거리 감쇠 (1 / (1 + d / kAudioFalloff)) 는 어댑터가 계산해 넘긴다 (옛 식 그대로),
   목소리 상한 = `AudioDesc::maxVoices`, pitch ≤ 0 거절, 반복 아닌 목소리는 끝까지 그린 뒤 `playing()` = false · `update` 가 자리를 거둔다.
   `Output::Offline` 은 장치 없이 `render()` 로 표본을 받는다 (시험 — 옛 "장치 없는 믹서" 자리).
3. **디코드** `platform::decodeSoundAsset` — Sonoryta 디코더 위에 Genesyra 소리 에셋 규칙 (1 · 2 채널, 8 ~ 192 kHz, 10 분) 을 그대로 둔다.
4. **기본 PACKAGE** — `sonoryta.lock.json` 의 판 (EXACT) · 플랫폼 URL · SHA-256 으로 받아 `SONORYTA_CACHE_DIR` 에 두고 `find_package`
   (`cmake/SonorytaDependency.cmake` — Sonoryta 저장소의 사본). SYSTEM · SOURCE 는 `SBX_SONORYTA_MODE` 로 남긴다. 잠금 파일의
   `sdks.Axiontela` 는 `axiontela.lock.json` 과 같아야 한다 — 다르면 구성이 멈춘다. Sonoryta 의 Config 는 이미 있는 `Axiontela::` 타깃을 쓴다.
5. Sonoryta 는 GenesyraPlatform 의 **PRIVATE** 의존이다. `<sonoryta/…>` 는 platform/audio 에서만 (tools/check_includes.py · 픽스처 2 개).
   패키지는 Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release lib 로 (`MAP_IMPORTED_CONFIG_*`).

## 결과

- **들리는 차이** (의도한 것): 출력이 [-1, 1] 자르기 대신 마스터 리미터 (−0.3 dBFS) 를 지난다 — 여러 소리가 겹친 큰 소리는 찌그러지지 않고
  눌린다. `stop` · `unload` 는 4 ms 감쇠 뒤 멈춘다 (딸깍 소리 없음 — VoiceId 는 바로 무효, 엔진 자리는 감쇠가 끝난 뒤 `update` 가 놓는다; 그래서 엔진 목소리 자리는 maxVoices × 2). 볼륨 · 버스 볼륨 바꿈은 한 렌더 블록에 걸쳐 이어진다. Windows 출력은 waveOut (약 60 ms) 대신 WASAPI 공유 모드.
  시뮬레이션 · WorldHash · 세이브 · 와이어는 오디오에 닿지 않으므로 바뀌지 않는다.
- **Linux · macOS 는 소리가 나지 않는다** (되돌림): Sonoryta 0.1 에는 ALSA · CoreAudio 출력 백엔드가 아직 없고, 그 OS 의 패키지도 없다.
  그 플랫폼의 구성은 `-D SBX_SONORYTA_MODE=SOURCE` 로 Sonoryta 체크아웃을 쓰고, 앱은 장치를 열지 못해 Null 로 간다 (경고 한 줄 — 이벤트는 센다).
  이 저장소의 CI 는 Windows 만이라 (ADR-0279) 막히는 것은 없다. Sonoryta 로드맵의 v0.2 (ALSA/PulseAudio · CoreAudio) 가 나오면 잠금 파일을 올린다.
- 새 구성은 처음 한 번 Sonoryta 패키지를 받는다 (Windows 약 5.8 MB). 오프라인이면 캐시에 같은 아카이브를 두거나 SYSTEM.
- 오디오의 버그 · 기능은 Sonoryta 저장소에서 고치고 새 판을 낸 뒤 잠금 파일을 올린다 (15-BUILD 5.5 — 단독 커밋).
- 대안: (가) 옛 믹서를 선택 옵션으로 남기기 — 두 구현을 같이 고쳐야 하고, 사용자 요청이 옛 소스 삭제라 하지 않았다. (나) Sonoryta 형을
  그대로 공개 — 호출하는 코드 · 시험을 모두 바꿔야 해 하지 않았다. (다) Linux · macOS 만 옛 장치를 남기기 — 옛 믹서가 함께 남아야 해 하지 않았다.
- 재검토: Sonoryta 가 Linux · macOS 출력 · 패키지를 내면 잠금 파일에 더한다. 3D 소리 · 스트리밍 (긴 음악) 을 게임에 열 때 새 ADR.
