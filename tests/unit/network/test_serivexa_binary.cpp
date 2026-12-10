// SBX_USE_SERIVEXA=ON: 컴포넌트 바이너리 와이어를 Serivexa legacy 코덱으로 바꾼 경로가 원래 ByteWriter/ByteReader 방문자와
// 같은지 본다 (docs/09-SERIALIZATION.md 5장의 바이트를 바꾸지 않는다). 엔진 컴포넌트 전부 (registerCoreComponents 와 같은
// 목록) × 무작위 값: 쓰기 바이트 동일, 변형한 입력의 수용 / 거절 동일, 둘 다 받으면 같은 값.
// OFF 빌드에서는 두 경로가 같은 코드라 검사할 것이 없다.

#include <doctest/doctest.h>

#if SBX_USE_SERIVEXA

#include <bit>
#include <random>
#include <string>
#include <vector>

#include "core/components/ai/Ai.hpp"
#include "core/components/core/Contacts.hpp"
#include "core/components/core/Identity.hpp"
#include "core/components/core/Lifetime.hpp"
#include "core/components/core/Movement.hpp"
#include "core/components/core/Tags.hpp"
#include "core/components/core/Transform.hpp"
#include "core/components/core/Velocity.hpp"
#include "core/components/debug/RandomWalk.hpp"
#include "core/components/game/CameraStart.hpp"
#include "core/components/game/GameOwner.hpp"
#include "core/components/game/GameScore.hpp"
#include "core/components/game/GameSession.hpp"
#include "core/components/game/ScriptState.hpp"
#include "core/components/game/ScriptTimer.hpp"
#include "core/components/game/SpawnPoint.hpp"
#include "core/components/life/Age.hpp"
#include "core/components/life/Life.hpp"
#include "core/serialization/BinaryCodec.hpp"

namespace sbx {
namespace {

using Rng = std::mt19937_64;

// 필드마다 무작위 값 (정수는 작은 값과 전체 범위를 섞는다, 실수는 임의 비트 — NaN 포함)
struct RandomFill {
    Rng& rng;

    template <class F>
    void field(std::string_view, F& value, ecs::Hint = ecs::Hint::None, const ecs::FieldMeta& = {}) {
        fill(value);
    }

    template <class F>
    void fill(F& v) {
        namespace codec = ecs::codec;
        if constexpr (std::is_same_v<F, bool>) {
            v = (rng() & 1) != 0;
        } else if constexpr (std::is_same_v<F, f32>) {
            v = std::bit_cast<f32>(static_cast<u32>(rng()));
        } else if constexpr (std::is_same_v<F, f64>) {
            v = std::bit_cast<f64>(static_cast<u64>(rng()));
        } else if constexpr (std::is_enum_v<F>) {
            std::underlying_type_t<F> raw{};
            fill(raw);
            v = static_cast<F>(raw);
        } else if constexpr (std::is_integral_v<F>) {
            const u64 r = rng();
            v = (r & 3) == 0 ? static_cast<F>(r >> 60) : static_cast<F>(r >> 2);
        } else if constexpr (std::is_same_v<F, Vec2> || std::is_same_v<F, Vec2i>) {
            fill(v.x);
            fill(v.y);
        } else if constexpr (std::is_same_v<F, ecs::EntityId>) {
            v = ecs::EntityId{rng()};
        } else if constexpr (codec::IsFixedString<F>::value) {
            std::string s(static_cast<usize>(rng() % (F::kCapacity + 1)), 'a');
            for (char& c : s) {
                c = static_cast<char>(0x20 + rng() % 0x5F);
            }
            (void)v.assign(s);
        } else if constexpr (codec::IsStdArray<F>::value) {
            for (auto& e : v) {
                fill(e);
            }
        } else if constexpr (codec::IsSmallVector<F>::value) {
            v.clear();
            const usize n = static_cast<usize>(rng() % 9);
            for (usize i = 0; i < n; ++i) {
                typename F::value_type e{};
                fill(e);
                v.push_back(std::move(e));
            }
        }
    }
};

class XorRefs final : public ecs::EntityRefCodec {
public:
    [[nodiscard]] u64 toWire(ecs::EntityId e) const override { return e.raw ^ 0x5A5A'0000'1234ull; }
    [[nodiscard]] ecs::EntityId fromWire(u64 v) const override { return ecs::EntityId{v ^ 0x5A5A'0000'1234ull}; }
};

// 원래 구현 (OFF 경로와 같은 코드)
template <class T>
std::vector<u8> legacyWrite(const T& c, const ecs::EntityRefCodec* refs) {
    std::vector<u8> out;
    ecs::ByteWriter w(out);
    ecs::BinaryWriteVisitor v(w, refs);
    ecs::visitConst(v, c);
    return out;
}

template <class T>
bool legacyRead(T& c, const std::vector<u8>& bytes, const ecs::EntityRefCodec* refs) {
    ecs::ByteReader r(bytes.data(), bytes.size());
    ecs::BinaryReadVisitor v(r, refs);
    reflect(v, c);
    return r.atEnd();
}

std::vector<u8> mutate(std::vector<u8> b, Rng& rng) {
    const u64 kind = rng() % 5;
    const usize at = b.empty() ? 0 : static_cast<usize>(rng() % b.size());
    if (kind == 0 && !b.empty()) {
        b[at] = static_cast<u8>(b[at] ^ (1u << (rng() % 8)));
    } else if (kind == 1 && !b.empty()) {
        b[at] = static_cast<u8>(rng());
    } else if (kind == 2) {
        b.insert(b.begin() + static_cast<std::ptrdiff_t>(at), static_cast<u8>(rng()));
    } else if (kind == 3 && !b.empty()) {
        b.erase(b.begin() + static_cast<std::ptrdiff_t>(at));
    } else {
        b.resize(b.empty() ? 0 : static_cast<usize>(rng() % b.size()));
    }
    return b;
}

struct Counts {
    int samples = 0;
    int bothAccepted = 0;
    int bothRejected = 0;
};

template <class T>
void checkComponent(Rng& rng, Counts& counts) {
    INFO(std::string(ecs::ComponentTraits<T>::kName));
    const XorRefs xorRefs;
    for (int i = 0; i < 40; ++i) {
        T c{};
        if (i > 0) {
            RandomFill f{rng};
            reflect(f, c);
        }
        for (const ecs::EntityRefCodec* refs : {static_cast<const ecs::EntityRefCodec*>(nullptr),
                                                static_cast<const ecs::EntityRefCodec*>(&xorRefs)}) {
            const std::vector<u8> expected = legacyWrite(c, refs);
            std::vector<u8> actual{0xEE}; // 덧붙이기 확인
            ecs::componentToBinary(c, actual, refs);
            REQUIRE(actual.size() == expected.size() + 1);
            CHECK(std::vector<u8>(actual.begin() + 1, actual.end()) == expected);
            ++counts.samples;

            for (int m = 0; m < 25; ++m) {
                const std::vector<u8> bytes = mutate(expected, rng);
                T a{};
                T b{};
                const bool okLegacy = legacyRead(a, bytes, refs);
                const bool okSerivexa = ecs::componentFromBinary(b, bytes.data(), bytes.size(), refs);
                CHECK(okLegacy == okSerivexa);
                if (okLegacy && okSerivexa) {
                    CHECK(legacyWrite(a, refs) == legacyWrite(b, refs));
                    ++counts.bothAccepted;
                } else if (!okLegacy && !okSerivexa) {
                    ++counts.bothRejected;
                }
            }
        }
    }
}

template <class... Ts>
Counts checkAll() {
    Rng rng(20261209);
    Counts counts;
    (checkComponent<Ts>(rng, counts), ...);
    return counts;
}

} // namespace

TEST_SUITE("network") {
    TEST_CASE("serivexa: binary component wire is byte-identical to the original codec for every core component") {
        using namespace comp;
        const Counts counts =
            checkAll<Transform, Velocity, Lifetime, Persistence, NetIdentity, Tags, PrefabSource, Age, Energy, Health,
                     Growth, Reproduce, RandomWalk, Movement, Collider, Sensor, Behavior, Path, GameSession, GameScore,
                     SpawnPoint, CameraStart, GameOwner, ScriptTimer, ScriptState, Trigger, Contacts>();
        MESSAGE("samples ", counts.samples, ", mutations both accepted ", counts.bothAccepted, ", both rejected ",
                counts.bothRejected);
        CHECK(counts.samples == 27 * 40 * 2);
        CHECK(counts.bothAccepted > 0);
        CHECK(counts.bothRejected > 0);
    }
}

} // namespace sbx

#endif // SBX_USE_SERIVEXA
