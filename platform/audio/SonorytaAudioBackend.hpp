#pragma once
// 오디오 출력 — Sonoryta 오디오 SDK 바이너리 패키지 (sonoryta.lock.json, ADR-0295) 위의 IAudioBackend. docs/07-PLATFORM.md 7장.
//
// 믹스 · 리샘플 · 버스 · 출력 장치 (Windows WASAPI) 는 Sonoryta 의 잠금 없는 엔진이 한다 — 오디오 스레드는 할당 · 잠금을
// 하지 않는다. 이 어댑터는 Genesyra 의 계약 (Audio.hpp) 만 맞춘다:
//   - 버스 4 개 (Master = 엔진 마스터 볼륨, Sfx · Ambient · Ui = Sonoryta 버스), 볼륨 0..1 로 자르기
//   - positional: 리스너와의 x 차이로 패닝 (kAudioPanRange), 거리로 줄이기 (kAudioFalloff) — 옛 MixerAudioBackend 와 같은 식
//   - 목소리 상한 = AudioDesc::maxVoices (넘으면 무효 VoiceId), pitch 0 이하 거절, 반복 아닌 목소리는 끝까지 그린 뒤
//     playing() 이 false · update() 가 자리를 거둔다 (NullAudioBackend 와 같은 수명 규칙)
//   - 출력은 Sonoryta 마스터 리미터 (−0.3 dBFS) 를 지난다 — 옛 믹서의 [-1, 1] 자르기 대신
//   - stop · unload 는 4 ms 감쇠 뒤 멈춘다 (딸깍 소리 없음) — VoiceId 는 바로 무효, 엔진 자리는 감쇠가 끝난 뒤 update 가 놓는다
//   - 볼륨 · 버스 볼륨 바꿈은 한 렌더 블록에 걸쳐 이어진다 (Sonoryta 의 끊김 방지)
// Sonoryta 헤더는 이 폴더의 .cpp 에서만 보인다 (pimpl — tools/check_includes.py). 모든 메서드는 한 스레드 (Audio.hpp 규칙).

#include <memory>
#include <span>
#include <string>

#include "foundation/types/Error.hpp"
#include "platform/common/Audio.hpp"

namespace sbx::platform {

inline constexpr f32 kAudioPanRange = 16.f; // positional: 리스너와 x 가 이만큼 떨어지면 한쪽 끝 (월드 단위)
inline constexpr f32 kAudioFalloff = 24.f;  // positional: 볼륨 = 1 / (1 + 거리 / 이것)

class SonorytaAudioBackend final : public IAudioBackend {
public:
    enum class Output : u8 {
        Device,  // OS 기본 출력 장치 (없거나 열지 못하면 init 이 false — 앱은 NullAudioBackend 로)
        Offline, // 장치 없음 — render() 로 표본을 직접 받는다 (시험 · 오프라인 렌더)
    };

    explicit SonorytaAudioBackend(Output output = Output::Device);
    ~SonorytaAudioBackend() override;
    SonorytaAudioBackend(const SonorytaAudioBackend&) = delete;
    SonorytaAudioBackend& operator=(const SonorytaAudioBackend&) = delete;

    bool init(const AudioDesc& desc) override;
    void shutdown() override;

    [[nodiscard]] SoundHandle load(const SoundAsset& asset) override; // samples 가 없거나 길이가 맞지 않으면 무효
    void unload(SoundHandle sound) override;

    [[nodiscard]] VoiceId play(SoundHandle sound, const PlayParams& params) override;
    void stop(VoiceId voice) override;
    [[nodiscard]] bool playing(VoiceId voice) const override;

    void setListener(Vec2 position) override;
    void setBusVolume(AudioBus bus, f32 volume) override;
    [[nodiscard]] f32 busVolume(AudioBus bus) const override;

    void update(f32 dtSeconds) override;
    [[nodiscard]] usize activeVoiceCount() const override;

    // Offline 만 — interleaved 를 frames × channels 개 채운다. Device 면 아무것도 하지 않는다
    void render(f32* interleaved, u32 frames);
    [[nodiscard]] const AudioDesc& desc() const noexcept;
    [[nodiscard]] std::string deviceName() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m;
};

// 소리 파일 → SoundAsset. 디코드는 Sonoryta (지금은 WAV — PCM 8 · 16 · 24 · 32 · float 32/64 · EXTENSIBLE). 믿지 않는 파일.
// Genesyra 의 소리 에셋 규칙은 그대로: 채널 1 · 2 (그 밖은 Unsupported), 표본율 kMinSoundRate ~ kMaxSoundRate,
// 길이 kMaxSoundFrames (넘으면 OutOfRange — 긴 소리는 스트리밍 [계획])
inline constexpr u64 kMaxSoundFrames = 48'000ull * 60 * 10; // 10 분 (48 kHz)
inline constexpr u32 kMinSoundRate = 8'000;
inline constexpr u32 kMaxSoundRate = 192'000;
[[nodiscard]] Expected<SoundAsset> decodeSoundAsset(std::span<const u8> bytes, std::string name = {});

} // namespace sbx::platform
