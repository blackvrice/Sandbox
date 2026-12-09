#pragma once
// 콘텐츠 편집의 규칙 (UI 없음 — UI-R10-01, ADR-0287): 고친 글을 이 컴퓨터에서 검사 · 오버레이 값으로 · "새 항목" 틀 · 스크립트
// 파일 ↔ 오버레이 id · 팩 파일 저장. 예전 ImGui "콘텐츠" 창 (editor/ui/ContentPanel — 지웠다) 의 그리기 아닌 부분을 그대로 옮겼다 —
// GraphicsUI 작업 공간의 콘텐츠 패널 (apps/client/ui/GuiContentModel) 과 Studio 앱 (탐색기의 새 스크립트) 이 쓴다.

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/content/ContentOverlay.hpp"
#include "core/serialization/JsonVisitor.hpp"
#include "editor/EditorHost.hpp"
#include "editor/services/ScriptAssist.hpp"

namespace sbx::content {
class ContentDatabase;
}

namespace sbx::editor {

namespace services {
class DocumentService;
}

// 검사 결과 한 줄
struct ContentIssue {
    bool error = true;
    std::string text;
};

// 팩 파일에 쓴 스크립트 — 다음 저장의 base (바깥 변경 감지)
struct SavedScript {
    std::string written; // 디스크에 쓴 바이트 (줄 끝 되돌린 것)
    std::string text;    // 그때의 편집기 글
};

// 고친 JSON 을 이 컴퓨터에서 검사한다 (오버레이에 넣어 콘텐츠 로더로). JSON 이 아니면 그 오류 하나.
// 이 항목과 관계된 문제만 (다른 파일의 경고는 뺀다). 오류가 없으면 true
[[nodiscard]] bool checkContentEdit(const IEditorHost& host, content::ContentKind kind, const std::string& id,
                                    const std::string& text, std::vector<ContentIssue>& out);
// "새 항목" 틀 (팩 파일 형식)
[[nodiscard]] ecs::Json contentTemplate(content::ContentKind kind, const std::string& id);
// 고친 텍스트 → 오버레이 값: JSON 종류는 파싱 (실패하면 discarded), 스크립트 (v0.3 M5-T2) 는 {"id", "source": 텍스트}
[[nodiscard]] ecs::Json contentEditValue(content::ContentKind kind, const std::string& id, const std::string& text);
// 스크립트 오버레이 id 의 팩 파일 (읽은 팩 폴더 / scripts/…) 에 글을 쓴다 (v0.9 M6-T8 조각 3, ADR-0131). base = saved 의 마지막
// 저장 · 없으면 팩을 읽은 때의 원문. 설치한 패키지 (.sandbox/packages/) 의 파일 · 폴더를 모르는 팩은 쓰지 않는다. 저장되면 saved 를 고친다
[[nodiscard]] ScriptSaveResult saveScriptEdit(const content::ContentDatabase& db, services::DocumentService& docs,
                                              const std::string& id, const std::string& text,
                                              std::map<std::string, SavedScript, std::less<>>& saved, bool force);
// 프로젝트 파일 → 스크립트 오버레이 id (v0.13 ST-08-4). 읽은 팩 폴더의 scripts/ 아래 · id 규칙 안의 .ts 만
[[nodiscard]] std::optional<std::string> scriptIdForFile(const content::ContentDatabase& db,
                                                         const std::filesystem::path& file);
// 새 스크립트 파일 (v0.13 ST-08-4) — 틀 (scriptTemplate) 을 그 팩 파일에 저장 (문서 서비스). 이미 있는 id · 파일이면 거절.
// 실패면 이유 (빈 글자 = 만들었다)
[[nodiscard]] std::string createScriptFile(const content::ContentDatabase& db, services::DocumentService& docs,
                                           const std::filesystem::path& file);
// 새 스크립트 파일의 틀 (시스템 하나 — id 는 파일의 오버레이 id)
[[nodiscard]] std::string scriptTemplate(const std::string& id);
// 진단의 "줄:열" 이 가리키는 소스 줄 — "\n  12 | <줄>" (오류 줄 보이기, 없는 줄이면 빈 문자열)
[[nodiscard]] std::string scriptExcerpt(const std::string& source, std::string_view pointer);

} // namespace sbx::editor
