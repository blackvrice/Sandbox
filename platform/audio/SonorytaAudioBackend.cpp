#include "platform/audio/SonorytaAudioBackend.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <vector>

#include <sonoryta/audio.hpp>

namespace sbx::platform {
namespace {

f32 clamp01(f32 v) noexcept {
    return std::isnan(v) ? 0.f : std::clamp(v, 0.f, 1.f);
}

constexpr f64 kStopFadeSeconds = 0.004; // Sonoryta Source::stop 의 감쇠 (딸깍 소리 방지)
constexpr u32 kEnginePeriod = 256;      // EngineConfig::bufferSize 기본 — 감쇠가 끝났는지 셀 때의 여유

} // namespace

struct SonorytaAudioBackend::Impl {
    struct SoundSlot {
        u32 generation = 0;
        bool live = false;
        sonoryta::ClipHandle clip;
    };
    struct VoiceSlot {
        u32 generation = 0;
        bool live = false;
        SoundHandle sound;
        PlayParams params;
        sonoryta::Source source;
    };
    // stop 한 소스 — 감쇠가 끝날 때까지 엔진 자리를 쥐고 있다가 update 가 놓는다 (Genesyra 의 목소리 자리는 바로 빈다)
    struct Draining {
        sonoryta::Source source;
        u64 releaseAt = 0; // 엔진 시계 (currentFrame) 가 여기를 지나면 놓는다
    };

    Output output;
    AudioDesc desc;
    std::optional<sonoryta::AudioEngine> engine;
    sonoryta::BusHandle buses[kAudioBusCount]; // [0] 은 쓰지 않는다 (Master = 엔진 마스터 볼륨)
    f32 busVolume[kAudioBusCount] = {1.f, 1.f, 1.f, 1.f};
    Vec2 listener;
    std::vector<SoundSlot> sounds;
    std::vector<VoiceSlot> voices; // 크기 = maxVoices
    std::vector<Draining> draining; // 엔진 목소리 자리 = maxVoices × 2 — 나머지 반이 감쇠 중인 소스

    [[nodiscard]] const SoundSlot* soundAt(SoundHandle h) const noexcept {
        if (!h.valid() || h.index >= sounds.size()) {
            return nullptr;
        }
        const SoundSlot& s = sounds[h.index];
        return s.live && s.generation == h.generation ? &s : nullptr;
    }
    [[nodiscard]] VoiceSlot* voiceAt(VoiceId v) noexcept {
        if (!v.valid() || v.index >= voices.size()) {
            return nullptr;
        }
        VoiceSlot& s = voices[v.index];
        return s.live && s.generation == v.generation ? &s : nullptr;
    }
    [[nodiscard]] const VoiceSlot* voiceAt(VoiceId v) const noexcept {
        return const_cast<Impl*>(this)->voiceAt(v);
    }

    // 볼륨 · 패닝 — positional 이면 리스너 기준 (옛 MixerAudioBackend 와 같은 식: 등파워 × √2 는 Sonoryta 의 2D 패닝)
    void applyMix(VoiceSlot& v) {
        f32 volume = v.params.volume;
        f32 pan = 0.f;
        if (v.params.positional) {
            const Vec2 d = v.params.position - listener;
            pan = std::clamp(d.x / kAudioPanRange, -1.f, 1.f);
            volume /= 1.f + std::sqrt(d.lengthSquared()) / kAudioFalloff;
        }
        v.source.setPan(pan);
        v.source.setVolume(volume);
    }

    // fade: 소리 나는 중에 멈춘다 (stop · unload) — 4 ms 감쇠 뒤 놓는다. 아니면 (끝까지 그린 목소리 · shutdown) 바로 놓는다
    void endVoice(VoiceSlot& v, bool fade) {
        if (!v.live) {
            return;
        }
        if (fade && engine) {
            v.source.stop();
            const u64 fadeFrames = static_cast<u64>(std::ceil(kStopFadeSeconds * static_cast<f64>(desc.sampleRate)));
            draining.push_back({std::move(v.source), engine->currentFrame() + fadeFrames + 2ull * kEnginePeriod});
        } else {
            v.source.release();
        }
        v.source = {};
        v.live = false;
        ++v.generation;
    }

    void releaseDrained(bool all) {
        const u64 now = engine ? engine->currentFrame() : 0;
        std::erase_if(draining, [&](Draining& d) {
            if (!all && now < d.releaseAt) {
                return false;
            }
            d.source.release();
            return true;
        });
    }
};

SonorytaAudioBackend::SonorytaAudioBackend(Output output) : m(std::make_unique<Impl>()) {
    m->output = output;
}

SonorytaAudioBackend::~SonorytaAudioBackend() {
    shutdown();
}

bool SonorytaAudioBackend::init(const AudioDesc& desc) {
    shutdown();
    sonoryta::EngineConfig cfg;
    cfg.sampleRate = desc.sampleRate;
    cfg.channels = desc.channels;
    cfg.maxVoices = std::max<u32>(desc.maxVoices, 1) * 2u; // 반은 감쇠 중인 (stop 한) 소스 몫
    cfg.maxBuses = static_cast<u32>(kAudioBusCount);
    cfg.backend = m->output == Output::Offline ? sonoryta::BackendKind::Offline : sonoryta::BackendKind::Default;
    cfg.fallbackToNull = false; // 장치가 없으면 init 실패 — 앱이 NullAudioBackend 로 바꾼다 (이벤트는 센다)
    m->engine.emplace(cfg);
    static constexpr const char* kBusNames[kAudioBusCount] = {"master", "sfx", "ambient", "ui"};
    for (usize b = 1; b < kAudioBusCount; ++b) {
        auto bus = m->engine->createBus(kBusNames[b]);
        if (!bus) {
            m->engine.reset();
            return false;
        }
        m->buses[b] = *bus;
    }
    if (auto started = m->engine->start(); !started) {
        m->engine.reset();
        return false;
    }
    m->desc = desc;
    m->desc.sampleRate = m->engine->sampleRate(); // 장치가 받은 대로
    m->desc.channels = m->engine->channels();
    m->voices.clear();
    m->voices.resize(desc.maxVoices);
    m->draining.clear();
    m->draining.reserve(static_cast<usize>(desc.maxVoices) * 2u);
    for (usize b = 0; b < kAudioBusCount; ++b) {
        setBusVolume(static_cast<AudioBus>(b), m->busVolume[b]);
    }
    return true;
}

void SonorytaAudioBackend::shutdown() {
    if (!m->engine) {
        return;
    }
    for (Impl::VoiceSlot& v : m->voices) {
        m->endVoice(v, false);
    }
    m->releaseDrained(true);
    for (Impl::SoundSlot& s : m->sounds) {
        if (s.live) {
            s.live = false;
            ++s.generation;
        }
    }
    m->engine->stop();
    m->engine.reset();
}

SoundHandle SonorytaAudioBackend::load(const SoundAsset& asset) {
    if (!m->engine || !asset.samples || asset.channels == 0 || asset.sampleRate == 0 ||
        asset.samples->size() != asset.frameCount * asset.channels) {
        return {};
    }
    auto clip = m->engine->createClip(*asset.samples, asset.sampleRate, asset.channels, asset.name);
    if (!clip) {
        return {};
    }
    auto it = std::ranges::find_if(m->sounds, [](const Impl::SoundSlot& s) { return !s.live; });
    if (it == m->sounds.end()) {
        m->sounds.push_back({});
        it = m->sounds.end() - 1;
    }
    it->live = true;
    it->clip = *clip;
    return SoundHandle{static_cast<u32>(it - m->sounds.begin()), it->generation};
}

void SonorytaAudioBackend::unload(SoundHandle sound) {
    const Impl::SoundSlot* s = m->soundAt(sound);
    if (s == nullptr) {
        return;
    }
    for (Impl::VoiceSlot& v : m->voices) {
        if (v.live && v.sound == sound) {
            m->endVoice(v, true);
        }
    }
    m->engine->unloadClip(s->clip); // 해제는 오디오 스레드가 놓은 뒤 (update)
    Impl::SoundSlot& slot = m->sounds[sound.index];
    slot.live = false;
    ++slot.generation;
}

VoiceId SonorytaAudioBackend::play(SoundHandle sound, const PlayParams& params) {
    const Impl::SoundSlot* s = m->soundAt(sound);
    if (s == nullptr || !(params.pitch > 0.f)) {
        return {};
    }
    auto it = std::ranges::find_if(m->voices, [](const Impl::VoiceSlot& v) { return !v.live; });
    if (it == m->voices.end()) {
        return {}; // 목소리 상한
    }
    sonoryta::Source src = m->engine->createSource(s->clip);
    if (!src.valid() && !m->draining.empty()) {
        m->releaseDrained(true); // 감쇠 중인 소스가 엔진 자리를 다 썼다 — 끊고 다시
        src = m->engine->createSource(s->clip);
    }
    if (!src.valid()) {
        return {};
    }
    it->live = true;
    it->sound = sound;
    it->params = params;
    it->params.volume = clamp01(params.volume);
    const usize bus = static_cast<usize>(params.bus) < kAudioBusCount ? static_cast<usize>(params.bus) : 1;
    it->source = std::move(src);
    if (bus != 0) {
        it->source.setBus(m->buses[bus]);
    }
    it->source.setLoop(params.loop);
    it->source.setPitch(params.pitch);
    m->applyMix(*it);
    it->source.play();
    return VoiceId{static_cast<u32>(it - m->voices.begin()), it->generation};
}

void SonorytaAudioBackend::stop(VoiceId voice) {
    if (Impl::VoiceSlot* v = m->voiceAt(voice)) {
        m->endVoice(*v, true);
    }
}

bool SonorytaAudioBackend::playing(VoiceId voice) const {
    const Impl::VoiceSlot* v = m->voiceAt(voice);
    return v != nullptr && v->source.playing();
}

void SonorytaAudioBackend::setListener(Vec2 position) {
    m->listener = position;
    for (Impl::VoiceSlot& v : m->voices) {
        if (v.live && v.params.positional) {
            m->applyMix(v);
        }
    }
}

void SonorytaAudioBackend::setBusVolume(AudioBus bus, f32 volume) {
    const usize b = static_cast<usize>(bus);
    if (b >= kAudioBusCount) {
        return;
    }
    m->busVolume[b] = clamp01(volume);
    if (!m->engine) {
        return;
    }
    if (b == 0) {
        m->engine->setMasterVolume(m->busVolume[0]);
    } else {
        m->engine->setBusVolume(m->buses[b], m->busVolume[b]);
    }
}

f32 SonorytaAudioBackend::busVolume(AudioBus bus) const {
    const usize b = static_cast<usize>(bus);
    return b < kAudioBusCount ? m->busVolume[b] : 0.f;
}

void SonorytaAudioBackend::update(f32 /*dtSeconds*/) {
    if (!m->engine) {
        return;
    }
    // 끝까지 그린 (반복 아닌) 목소리를 거둔다 — 오디오 시계는 장치가 진행하므로 dt 는 쓰지 않는다
    for (Impl::VoiceSlot& v : m->voices) {
        if (v.live && !v.source.playing()) {
            m->endVoice(v, false);
        }
    }
    m->releaseDrained(false);
    m->engine->update(); // 장치 복구 · 놓은 클립 해제
}

usize SonorytaAudioBackend::activeVoiceCount() const {
    usize n = 0;
    for (const Impl::VoiceSlot& v : m->voices) {
        n += v.live && v.source.playing() ? 1 : 0;
    }
    return n;
}

void SonorytaAudioBackend::render(f32* interleaved, u32 frames) {
    if (m->engine && m->output == Output::Offline) {
        (void)m->engine->render(interleaved, frames);
    }
}

const AudioDesc& SonorytaAudioBackend::desc() const noexcept {
    return m->desc;
}

std::string SonorytaAudioBackend::deviceName() const {
    return m->engine ? m->engine->deviceName() : std::string{};
}

Expected<SoundAsset> decodeSoundAsset(std::span<const u8> bytes, std::string name) {
    sonoryta::DecodeOptions options;
    options.maxFrames = kMaxSoundFrames;
    auto decoded = sonoryta::decodeMemory(bytes, options);
    if (!decoded) {
        return std::unexpected(decoded.error());
    }
    if (decoded->channels() < 1 || decoded->channels() > 2) {
        return makeError(ErrorCode::Unsupported, std::format("소리: 채널 {} — 1 · 2 만", decoded->channels()),
                         "decodeSoundAsset");
    }
    if (decoded->sampleRate < kMinSoundRate || decoded->sampleRate > kMaxSoundRate) {
        return makeError(ErrorCode::Unsupported,
                         std::format("소리: 표본율 {} — {} ~ {}", decoded->sampleRate, kMinSoundRate, kMaxSoundRate),
                         "decodeSoundAsset");
    }
    SoundAsset sa;
    sa.name = std::move(name);
    sa.sampleRate = decoded->sampleRate;
    sa.channels = decoded->channels();
    sa.frameCount = decoded->frames();
    sa.samples = std::make_shared<const std::vector<f32>>(std::move(decoded->samples));
    return sa;
}

} // namespace sbx::platform
