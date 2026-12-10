// 컴포넌트 바이너리 와이어 (core/serialization/BinaryCodec.hpp) 의 구현 Serivexa legacy 코덱 (ADR-0294) 이 옛 Genesyra 구현과
// 바이트 · 수용/거절이 같은지 본다 — docs/09-SERIALIZATION.md 5장의 바이트를 바꾸지 않는다 (세이브 · 복제 · 리플레이 · 골든).
// 옛 구현 (ByteWriter · ByteReader · BinaryWrite/ReadVisitor) 은 엔진에서 지웠고 여기에 기준 (reference) 으로만 남는다.
// 엔진 컴포넌트 전부 (registerCoreComponents 와 같은 목록) × 무작위 값: 쓰기 바이트 동일, 변형한 입력의 수용 / 거절 동일,
// 둘 다 받으면 같은 값. 동적 컴포넌트 (카탈로그의 writeBinary · readBinary) 도 같은 기준으로.

#include <doctest/doctest.h>

#include <bit>
#include <cstring>
#include <limits>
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
#include "core/ecs/ComponentCatalog.hpp"
#include "core/ecs/DynamicComponent.hpp"
#include "core/serialization/BinaryCodec.hpp"

namespace sbx {
namespace {

// --- 기준: 옛 Genesyra 구현 (Serivexa 이전 core/serialization/BinaryCodec.hpp 그대로) ---------------------------------
namespace reference {

class ByteWriter {
public:
    explicit ByteWriter(std::vector<u8>& out) noexcept : m_out(out) {}
    void u8v(u8 v) { m_out.push_back(v); }
    void varU(u64 v) {
        while (v >= 0x80) {
            m_out.push_back(static_cast<u8>((v & 0x7F) | 0x80));
            v >>= 7;
        }
        m_out.push_back(static_cast<u8>(v));
    }
    void varI(i64 v) { varU((static_cast<u64>(v) << 1) ^ static_cast<u64>(v >> 63)); }
    void fixed32(u32 v) {
        for (int i = 0; i < 4; ++i) {
            m_out.push_back(static_cast<u8>(v >> (8 * i)));
        }
    }
    void fixed64(u64 v) {
        for (int i = 0; i < 8; ++i) {
            m_out.push_back(static_cast<u8>(v >> (8 * i)));
        }
    }
    void bytes(const char* p, usize n) { m_out.insert(m_out.end(), p, p + n); }

private:
    std::vector<u8>& m_out;
};

class ByteReader {
public:
    ByteReader(const u8* data, usize size) noexcept : m_data(data), m_size(size) {}
    [[nodiscard]] u8 u8v() {
        if (m_error || m_pos >= m_size) {
            m_error = true;
            return 0;
        }
        return m_data[m_pos++];
    }
    [[nodiscard]] u64 varU() {
        u64 v = 0;
        for (u32 shift = 0; shift < 64; shift += 7) {
            const u8 b = u8v();
            if (m_error) {
                return 0;
            }
            if (shift == 63 && (b & 0x7E) != 0) {
                break;
            }
            v |= static_cast<u64>(b & 0x7F) << shift;
            if ((b & 0x80) == 0) {
                return v;
            }
        }
        m_error = true;
        return 0;
    }
    [[nodiscard]] i64 varI() {
        const u64 z = varU();
        return static_cast<i64>(z >> 1) ^ -static_cast<i64>(z & 1);
    }
    [[nodiscard]] u32 fixed32() {
        u32 v = 0;
        for (int i = 0; i < 4; ++i) {
            v |= static_cast<u32>(u8v()) << (8 * i);
        }
        return v;
    }
    [[nodiscard]] u64 fixed64() {
        u64 v = 0;
        for (int i = 0; i < 8; ++i) {
            v |= static_cast<u64>(u8v()) << (8 * i);
        }
        return v;
    }
    // n 바이트를 가리킨다 (남은 것보다 많으면 오류)
    [[nodiscard]] const u8* take(usize n) {
        if (m_error || m_size - m_pos < n) {
            m_error = true;
            return nullptr;
        }
        const u8* p = m_data + m_pos;
        m_pos += n;
        return p;
    }
    void fail() noexcept { m_error = true; }
    [[nodiscard]] bool error() const noexcept { return m_error; }
    [[nodiscard]] bool atEnd() const noexcept { return !m_error && m_pos == m_size; }

private:
    const u8* m_data;
    usize m_size;
    usize m_pos = 0;
    bool m_error = false;
};

class BinaryWriteVisitor {
public:
    BinaryWriteVisitor(ByteWriter& w, const ecs::EntityRefCodec* refs) noexcept : m_w(w), m_refs(refs) {}

    template <class F>
    void field(std::string_view /*name*/, F& value, ecs::Hint = ecs::Hint::None, const ecs::FieldMeta& = {}) {
        put(value);
    }

private:
    template <class F>
    void put(const F& v) {
        static_assert(ecs::codec::Supported<F>, "Binary: 지원하지 않는 필드 타입 (core/serialization/FieldCodec.hpp)");
        if constexpr (std::is_same_v<F, bool>) {
            m_w.u8v(v ? 1 : 0);
        } else if constexpr (std::is_same_v<F, f32>) {
            m_w.fixed32(std::bit_cast<u32>(v));
        } else if constexpr (std::is_same_v<F, f64>) {
            m_w.fixed64(std::bit_cast<u64>(v));
        } else if constexpr (std::is_enum_v<F>) {
            put(static_cast<std::underlying_type_t<F>>(v));
        } else if constexpr (std::is_integral_v<F> && std::is_signed_v<F>) {
            m_w.varI(static_cast<i64>(v));
        } else if constexpr (std::is_integral_v<F>) {
            m_w.varU(static_cast<u64>(v));
        } else if constexpr (std::is_same_v<F, Vec2>) {
            put(v.x);
            put(v.y);
        } else if constexpr (std::is_same_v<F, Vec2i>) {
            put(v.x);
            put(v.y);
        } else if constexpr (std::is_same_v<F, ecs::EntityId>) {
            m_w.varU(m_refs != nullptr ? m_refs->toWire(v) : v.raw);
        } else if constexpr (ecs::codec::IsFixedString<F>::value) {
            m_w.varU(v.size());
            m_w.bytes(v.view().data(), v.size());
        } else if constexpr (ecs::codec::IsStdArray<F>::value) {
            for (const auto& e : v) {
                put(e);
            }
        } else if constexpr (ecs::codec::IsSmallVector<F>::value) {
            m_w.varU(v.size());
            for (const auto& e : v) {
                put(e);
            }
        }
    }

    ByteWriter& m_w;
    const ecs::EntityRefCodec* m_refs;
};

class BinaryReadVisitor {
public:
    BinaryReadVisitor(ByteReader& r, const ecs::EntityRefCodec* refs) noexcept : m_r(r), m_refs(refs) {}

    template <class F>
    void field(std::string_view /*name*/, F& value, ecs::Hint = ecs::Hint::None, const ecs::FieldMeta& = {}) {
        get(value);
    }

private:
    template <class F>
    void get(F& v) {
        static_assert(ecs::codec::Supported<F>, "Binary: 지원하지 않는 필드 타입 (core/serialization/FieldCodec.hpp)");
        if constexpr (std::is_same_v<F, bool>) {
            const u8 b = m_r.u8v();
            if (b > 1) {
                m_r.fail();
            }
            v = b != 0;
        } else if constexpr (std::is_same_v<F, f32>) {
            v = std::bit_cast<f32>(m_r.fixed32());
        } else if constexpr (std::is_same_v<F, f64>) {
            v = std::bit_cast<f64>(m_r.fixed64());
        } else if constexpr (std::is_enum_v<F>) {
            std::underlying_type_t<F> raw{};
            get(raw);
            v = static_cast<F>(raw);
        } else if constexpr (std::is_integral_v<F> && std::is_signed_v<F>) {
            const i64 x = m_r.varI();
            if (x < static_cast<i64>(std::numeric_limits<F>::min()) ||
                x > static_cast<i64>(std::numeric_limits<F>::max())) {
                m_r.fail();
                return;
            }
            v = static_cast<F>(x);
        } else if constexpr (std::is_integral_v<F>) {
            const u64 x = m_r.varU();
            if (x > static_cast<u64>(std::numeric_limits<F>::max())) {
                m_r.fail();
                return;
            }
            v = static_cast<F>(x);
        } else if constexpr (std::is_same_v<F, Vec2> || std::is_same_v<F, Vec2i>) {
            get(v.x);
            get(v.y);
        } else if constexpr (std::is_same_v<F, ecs::EntityId>) {
            const u64 w = m_r.varU();
            v = m_refs != nullptr ? m_refs->fromWire(w) : ecs::EntityId{w};
        } else if constexpr (ecs::codec::IsFixedString<F>::value) {
            const u64 n = m_r.varU();
            if (n > F::kCapacity) {
                m_r.fail();
                return;
            }
            const u8* p = m_r.take(static_cast<usize>(n));
            if (p != nullptr) {
                (void)v.assign(std::string_view(reinterpret_cast<const char*>(p), static_cast<usize>(n)));
            }
        } else if constexpr (ecs::codec::IsStdArray<F>::value) {
            for (auto& e : v) {
                get(e);
            }
        } else if constexpr (ecs::codec::IsSmallVector<F>::value) {
            const u64 n = m_r.varU();
            if (n > ecs::kMaxBinarySequence) {
                m_r.fail();
                return;
            }
            v.clear();
            for (u64 i = 0; i < n && !m_r.error(); ++i) {
                typename F::value_type e{};
                get(e);
                v.push_back(std::move(e));
            }
        }
    }

    ByteReader& m_r;
    const ecs::EntityRefCodec* m_refs;
};

} // namespace reference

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

// 기준 구현으로 쓰기 · 읽기
template <class T>
std::vector<u8> legacyWrite(const T& c, const ecs::EntityRefCodec* refs) {
    std::vector<u8> out;
    reference::ByteWriter w(out);
    reference::BinaryWriteVisitor v(w, refs);
    ecs::visitConst(v, c);
    return out;
}

template <class T>
bool legacyRead(T& c, const std::vector<u8>& bytes, const ecs::EntityRefCodec* refs) {
    reference::ByteReader r(bytes.data(), bytes.size());
    reference::BinaryReadVisitor v(r, refs);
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

    TEST_CASE("serivexa: dynamic components (catalog writeBinary · readBinary) match the original codec") {
        ecs::DynamicComponentDesc d;
        d.name = "game_x.wire";
        d.version = 1;
        d.flags = ecs::ComponentFlags::Persistent;
        d.fields = {
            {"pos", ecs::DynamicFieldKind::Vec2, 1.5, -2.0, false, 0, 0},
            {"level", ecs::DynamicFieldKind::I32, 3, 0, true, 1, 99},
            {"hp", ecs::DynamicFieldKind::F32, 50, 0, true, 0, 100},
            {"owner", ecs::DynamicFieldKind::EntityRef, 0, 0, false, 0, 0},
            {"alive", ecs::DynamicFieldKind::Bool, 1, 0, false, 0, 0},
            {"mood", ecs::DynamicFieldKind::Enum, 2, 0, false, 0, 0},
            {"big", ecs::DynamicFieldKind::F64, 0.25, 0, false, 0, 0},
        };
        ecs::ComponentCatalog cat;
        REQUIRE(cat.addDynamic(d).has_value());
        const ecs::ComponentInfo* info = cat.find("game_x.wire");
        REQUIRE(info != nullptr);
        REQUIRE(info->dynamicLayout != nullptr);
        const ecs::DynamicComponentLayout& layout = *info->dynamicLayout;

        auto pool = info->makePool();
        const ecs::EntityId e = ecs::EntityId::make(4, 1);
        auto* data = static_cast<std::byte*>(pool->emplaceDefaultRaw(e, 0));
        auto back = info->makePool();
        auto* got = static_cast<std::byte*>(back->emplaceDefaultRaw(e, 0));

        Rng rng(20261210);
        const XorRefs xorRefs;
        int accepted = 0;
        int rejected = 0;
        for (int i = 0; i < 200; ++i) {
            if (i > 0) {
                RandomFill f{rng};
                ecs::reflectDynamic(f, layout, data);
            }
            for (const ecs::EntityRefCodec* refs : {static_cast<const ecs::EntityRefCodec*>(nullptr),
                                                    static_cast<const ecs::EntityRefCodec*>(&xorRefs)}) {
                std::vector<u8> expected;
                reference::ByteWriter w(expected);
                reference::BinaryWriteVisitor wv(w, refs);
                ecs::reflectDynamicConst(wv, layout, data);
                std::vector<u8> actual{0xEE};
                info->writeBinary(data, actual, refs);
                REQUIRE(actual.size() == expected.size() + 1);
                CHECK(std::vector<u8>(actual.begin() + 1, actual.end()) == expected);

                for (int m = 0; m < 10; ++m) {
                    const std::vector<u8> bytes = mutate(expected, rng);
                    reference::ByteReader r(bytes.data(), bytes.size());
                    reference::BinaryReadVisitor rv(r, refs);
                    std::vector<std::byte> ref(info->size);
                    std::memcpy(ref.data(), data, info->size);
                    ecs::reflectDynamic(rv, layout, ref.data());
                    const bool okReference = r.atEnd();
                    const bool okSerivexa = info->readBinary(got, bytes.data(), bytes.size(), refs);
                    CHECK(okReference == okSerivexa);
                    if (okReference && okSerivexa) {
                        CHECK(std::memcmp(ref.data(), got, info->size) == 0);
                        ++accepted;
                    } else if (!okReference && !okSerivexa) {
                        ++rejected;
                    }
                }
            }
        }
        CHECK(accepted > 0);
        CHECK(rejected > 0);
    }
}

} // namespace sbx

