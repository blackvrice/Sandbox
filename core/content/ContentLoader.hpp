#pragma once
// 콘텐츠 팩 로더 + 검증기. docs/11-CONTENT-SCHEMA.md 1·8장, docs/09-SERIALIZATION.md 7장.
//
//   content/<dir>/pack.json            {"id", "version", "requires", "description"}
//                 tags.json            ["animal", ...]
//                 terrain.json         [{"id", "moveCost", "flags"}, ...]
//                 prefabs/*.json       Prefab 하나 또는 배열
//                 rules/*.json         Rule 배열
//                 behaviors/*.json     BehaviorGraph 하나
//                 scripts/**/*.ts      GenesyraScript — 로드 0 단계에서 팩마다 컴파일, defineComponent → 콘텐츠의
//                 카탈로그
//                                      (ContentDatabase::worldCatalog — v0.3 M3-T2, ADR-0059 6)
//                 presentation/**      클라 전용 — 읽지 않고 contentHash 에서도 뺀다
//   + 월드 오버레이 (ADR-0030): 읽은 파일 텍스트를 DB 에 남겨(ContentSources) applyOverlay 가 다시 만든다
//
// 로드 순서: 요청한 팩 + requires 를 위상 정렬 (동순위는 id), 팩 안의 파일은 경로 문자열 정렬 (04 4.5).
// 검증 규칙 V1~V7 (11 8장). 문제를 모두 모아 돌려준다 — 첫 오류에서 멈추지 않는다.
// 메시지 형식: "<팩 폴더>/<파일>:<JSON 포인터>: <규칙> — <설명>"

#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "core/content/ContentDatabase.hpp"
#include "core/ecs/ComponentCatalog.hpp"

namespace sbx::content {

struct ContentIssue {
    enum class Severity : u8 { Error, Warning };
    Severity severity = Severity::Error;
    std::string rule;    // "V1" … "V7", "IO", "JSON"
    std::string file;    // "eco/prefabs/rabbit.json"
    std::string pointer; // "/components/life.energy/value"
    std::string message;
    std::string help{}; // 고치는 법 한 줄 — 스크립트 진단 (S 코드) 만 (v0.9 M6-T4), 그 밖은 비었다

    [[nodiscard]] std::string describe() const;
    // describe() + 줄바꿈 + "    고치는 법: …" (help 가 있을 때 — 사람에게 보일 출력)
    [[nodiscard]] std::string describeWithHelp() const;
};

struct ContentLoadResult {
    ContentDatabase db; // ok() 일 때만 쓸 수 있다
    std::vector<ContentIssue> issues;

    [[nodiscard]] bool ok() const noexcept;
    [[nodiscard]] usize errorCount() const noexcept;
    [[nodiscard]] usize warningCount() const noexcept;
};

// 팩을 찾을 폴더 하나 (v0.4 M3-T2 — 프로젝트의 content/ 와 설치한 패키지 .sandbox/packages/). prefix 는 그 루트의 팩
// 폴더 이름 앞에 붙는다 (문제의 file · 스크립트 로그 — 표시뿐, contentHash 와 무관)
struct ContentRoot {
    std::filesystem::path dir;
    std::string prefix;
};

class ContentLoader {
public:
    // root 아래에서 packIds 와 그 requires 를 찾아 읽는다. 팩 폴더 이름은 무엇이든 되고, pack.json 의 id 로 찾는다.
    // catalog 는 엔진 카탈로그 (동적 컴포넌트가 든 다른 콘텐츠의 월드 카탈로그를 넘겨도 동적 컴포넌트를 빼고 시작한다).
    [[nodiscard]] static ContentLoadResult load(const std::filesystem::path& root, std::span<const std::string> packIds,
                                                const ecs::ComponentCatalog& catalog);
    // 여러 루트 — 차례로 훑고, 같은 팩 id 가 두 루트 (또는 두 폴더) 에 있으면 V1 오류. 루트 자체의 문제는 첫 루트의
    // 경로로 온다. 없는 루트 폴더는 첫 루트가 아니면 건너뛴다
    [[nodiscard]] static ContentLoadResult load(std::span<const ContentRoot> roots,
                                                std::span<const std::string> packIds,
                                                const ecs::ComponentCatalog& catalog);
    // base 의 팩 원본(sources)에 오버레이를 얹어 다시 만든다 (디스크를 읽지 않는다 — ADR-0030). 오버레이 항목은 같은 id
    // 의 팩 항목을 바꾸거나 새로 더한다. 검증은 팩과 같다 (V1~V7 — 문제는 "overlay/<종류>/<id>.json" 이름으로). 결과 DB
    // 의 contentHash 는 base 와 같고 overlay() 가 이 오버레이다. base 가 팩 없이 만든 DB 면 빈 오버레이만 된다
    [[nodiscard]] static ContentLoadResult applyOverlay(const ContentDatabase& base, const ContentOverlay& overlay,
                                                        const ecs::ComponentCatalog& catalog);
};

// 편의: 오류가 있으면 처음 몇 개를 묶은 Error 로
[[nodiscard]] Expected<ContentDatabase> loadContent(const std::filesystem::path& root,
                                                    std::span<const std::string> packIds,
                                                    const ecs::ComponentCatalog& catalog);

// 엔진이 관리하는 컴포넌트 — Prefab·명령이 직접 넣을 수 없다 (core.tags 는 Prefab 의 "tags" 로)
[[nodiscard]] bool isEngineManagedComponent(std::string_view name) noexcept;
// 서버가 몰라도 되는 컴포넌트 접두사 (Opaque 로 보관): render. client.
[[nodiscard]] bool isOpaqueAllowedComponent(std::string_view name) noexcept;

} // namespace sbx::content
