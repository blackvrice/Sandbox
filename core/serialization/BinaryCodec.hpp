#pragma once
// 리플렉션 ↔ 바이트 (컴포넌트 값의 와이어 형식 — 복제, docs/08-NETWORK.md 6장 · docs/09-SERIALIZATION.md 5장, Phase
// 10). 구현은 Serivexa 직렬화 SDK 바이너리 패키지의 Genesyra legacy 코덱 (serivexa::binary::legacy — ADR-0294). 이 파일은
// reflect 방문을 Serivexa Archive 로 넘기는 다리와 EntityId 변환만 갖는다.
//
// 바이트 정렬 (비트스트림 안에 길이 붙은 바이트열로 들어간다 — 모르는 컴포넌트는 건너뛸 수 있게):
//   bool 1 바이트 · 부호 없는 정수 LEB128 · 부호 있는 정수 zigzag LEB128 · enum = 바탕 타입 규칙
//   f32 4 바이트 / f64 8 바이트 리틀 엔디안 IEEE 비트 그대로 (양자화 없음 — 서버 값과 비트 단위로 같다)
//   Vec2 = f32 둘 · Vec2i = zigzag 둘 · FixedString = 길이 + 바이트 · std::array = 원소 N 개 · SmallVector = 개수 +
//   원소 EntityId = EntityRefCodec 로 바꾼 u64 (복제: NetEntityId — 모르는 대상이면 0 → 받는 쪽은 null)
// 읽기 오류(끝 넘음 · 상한 · 너무 긴 varint)는 실패 — 예외 없음. 실패하면 component 가 일부만 바뀌었을 수 있다.
// 이 바이트가 옛 구현 (ByteWriter · BinaryWrite/ReadVisitor — 지웠다) 과 같다는 것은 tests/unit/network/test_serivexa_binary.cpp
// 가 그 옛 구현을 기준으로 엔진 컴포넌트 전부에 대해 본다.
// [계획] FieldMeta.quantizeBits 양자화 (측정 뒤, 08 6.5).

#include <array>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

#include <serivexa/binary/LegacyCodec.hpp>

#include "core/ecs/Reflection.hpp"
#include "core/serialization/FieldCodec.hpp"

// Genesyra 와이어 규칙: Vec2 = f32 둘 · Vec2i = 부호 정수 둘 (sbx::Vec2 = axiontela::Vec2 — foundation/math/Vec2.hpp).
// Serivexa 는 게임 타입을 모른다 — 어댑터는 Genesyra 쪽에 둔다
template <>
struct serivexa::TypeAdapter<axiontela::Vec2> {
    using Surrogate = std::array<serivexa::f32, 2>;
    static Surrogate toSurrogate(const axiontela::Vec2& v) { return {v.x, v.y}; }
    static axiontela::Vec2 fromSurrogate(Surrogate&& s) { return {s[0], s[1]}; }
};

template <>
struct serivexa::TypeAdapter<axiontela::Vec2i> {
    using Surrogate = std::array<serivexa::i32, 2>;
    static Surrogate toSurrogate(const axiontela::Vec2i& v) { return {v.x, v.y}; }
    static axiontela::Vec2i fromSurrogate(Surrogate&& s) { return {s[0], s[1]}; }
};

namespace sbx::ecs {

// EntityId 필드 ↔ 와이어 값 (복제는 NetEntityId). null 이면 둘 다 0 · kNullEntity
class EntityRefCodec {
public:
    EntityRefCodec() = default;
    EntityRefCodec(const EntityRefCodec&) = default;
    EntityRefCodec& operator=(const EntityRefCodec&) = default;
    EntityRefCodec(EntityRefCodec&&) = default;
    EntityRefCodec& operator=(EntityRefCodec&&) = default;
    virtual ~EntityRefCodec() = default;
    [[nodiscard]] virtual u64 toWire(EntityId e) const = 0;
    [[nodiscard]] virtual EntityId fromWire(u64 v) const = 0;
};

inline constexpr usize kMaxBinarySequence = 4096;

// reflect 의 field(name, value, Hint, FieldMeta) 를 Serivexa legacy Archive 의 값 쓰기 · 읽기 (write · read) 로 넘긴다.
// EntityId 는 여기서 EntityRefCodec 으로 와이어 u64 로 바꾼다 (Serivexa 는 게임 데이터 모델을 모른다).
// Archive::field(name, …) 를 쓰지 않는다 — 필드마다 오류 경로 (FieldPath — 이름을 std::string 으로 쌓는다) 를 만들어 복제 스냅숏
// 만들기가 30 ~ 50 % 느려졌다 (net.snapshot, 측정 — DEVELOPMENT_LOG 2026-12-10). 바이트는 같다 (위치 기반 형식 — 이름은 와이어에 없다).
// 첫 실패 뒤 필드는 건너뛴다 — 결과 (성공 · 실패) 는 옛 구현 (오류 플래그 뒤 읽기는 아무 것도 하지 않았다) 과 같다.
namespace serivexa_bridge {

template <class Archive>
class FieldBridge {
public:
    explicit FieldBridge(Archive& ar, const EntityRefCodec* refs) noexcept : m_ar(ar), m_refs(refs) {}

    template <class F>
    void field(std::string_view /*name*/, F& value, Hint = Hint::None, const FieldMeta& = {}) {
        static_assert(codec::Supported<F>, "Binary: 지원하지 않는 필드 타입 (core/serialization/FieldCodec.hpp)");
        if (!m_ok) {
            return;
        }
        if constexpr (std::is_same_v<F, EntityId>) {
            if constexpr (kWrites) {
                const u64 wire = m_refs != nullptr ? m_refs->toWire(value) : value.raw;
                m_ok = m_ar.write(wire).has_value();
            } else {
                u64 wire = 0;
                m_ok = m_ar.read(wire).has_value();
                if (m_ok) {
                    value = m_refs != nullptr ? m_refs->fromWire(wire) : EntityId{wire};
                }
            }
        } else if constexpr (kWrites) {
            m_ok = m_ar.write(value).has_value();
        } else {
            m_ok = m_ar.read(value).has_value();
        }
    }

    [[nodiscard]] bool ok() const noexcept { return m_ok; }

private:
    static constexpr bool kWrites = Archive::kIsOutput;
    Archive& m_ar;
    const EntityRefCodec* m_refs;
    bool m_ok = true;
};

inline const serivexa::binary::legacy::Options& options() {
    static const serivexa::binary::legacy::Options o = [] {
        serivexa::binary::legacy::Options x;
        x.maxSmallVectorElements = kMaxBinarySequence;
        return x;
    }();
    return o;
}

} // namespace serivexa_bridge

// 컴포넌트 값 → out 끝에 덧붙인다. visit(visitor) 는 쓰기 전용 방문자로 필드를 돈다 (visitConst · reflectDynamicConst).
template <class Visit>
void binaryWrite(std::vector<u8>& out, const EntityRefCodec* refs, Visit&& visit) {
    const usize start = out.size();
    serivexa::binary::legacy::OutputArchive ar(out, serivexa_bridge::options());
    serivexa_bridge::FieldBridge<serivexa::binary::legacy::OutputArchive> bridge(ar, refs);
    visit(bridge);
    // 쓰기는 배열 깊이 상한 (128 — 컴포넌트 필드는 1 ~ 2 단) 밖에 실패할 곳이 없다 — 실패하면 out 은 원래 길이로
    if (!bridge.ok()) {
        out.resize(start);
    }
}

// bytes → 컴포넌트. 정확히 다 써야 성공 (남거나 모자라면 false). 실패하면 값이 일부만 바뀌었을 수 있다.
template <class Visit>
[[nodiscard]] bool binaryRead(const u8* data, usize size, const EntityRefCodec* refs, Visit&& visit) {
    serivexa::binary::legacy::InputArchive ar(std::span<const u8>(data, size), serivexa_bridge::options());
    serivexa_bridge::FieldBridge<serivexa::binary::legacy::InputArchive> bridge(ar, refs);
    visit(bridge);
    return bridge.ok() && ar.reader().atEnd();
}

template <Reflectable T>
void componentToBinary(const T& c, std::vector<u8>& out, const EntityRefCodec* refs) {
    binaryWrite(out, refs, [&c](auto& v) { visitConst(v, c); });
}

// bytes 를 정확히 다 써야 성공 (남거나 모자라면 false)
template <Reflectable T>
[[nodiscard]] bool componentFromBinary(T& c, const u8* data, usize size, const EntityRefCodec* refs) {
    return binaryRead(data, size, refs, [&c](auto& v) { reflect(v, c); });
}

} // namespace sbx::ecs
