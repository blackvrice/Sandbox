#pragma once
// GenesyraIDE 작업 공간 (IDE-P3, ADR-0217) — 한 OS 창 안의 IDE 셸. 공용 DockWorkspace (GenesyraGuiKit — Studio 작업 공간과 같은 도킹 ·
// 메뉴 바 · 아래 띠) 위에 IDE 패널을 놓는다:
//
//   ┌ 메뉴 바: 파일 · 편집 · 이동 · 보기 · 빌드 · 도움말 ──────────────────────┐
//   │ 툴바: 폴더 열기 · 저장 · 모두 저장 | 검사 · 빌드 · 실행 · 테스트 세션 · 중지 | 프로젝트에서 찾기 · 팔레트 · 설정 (ADR-0229) │
//   │ 프로젝트 탐색기 │ 편집기 (탭 · 코드 편집 컨트롤)                          │
//   │                 ├──────────────────────────────────────────────────────────┤
//   │                 │ 출력 | 문제 | 찾기 결과 (참조)                           │
//   └ 상태 표시줄: 상태 · UTF-8 · 줄 · 칸 · 형식 ──────────────────────────────────┘
//
// 게임 월드 · 시뮬레이션 · 네트워크를 모른다 (GenesyraCore 의 ECS 를 돌리지 않는다). 파일은 IdeProject · IdeDocuments (원자적 저장 ·
// 바깥 변경 감지) 로만, 탐색기의 새 파일 · 새 폴더 · 이름 바꾸기 · 옮기기 · 복제 · 휴지통은 ProjectFiles (Studio 와 같은 규칙) 로만 한다
// (ADR-0220 — 맥락 메뉴 · F2 · Delete, 열린 문서는 따라 옮긴다, 고친 문서가 걸리면 거절). 단축키: Ctrl+S 저장 · Ctrl+Shift+S 모두 저장 · Ctrl+W 닫기 · Ctrl+Tab 다음 문서 · Ctrl+Q 끝내기,
// 편집기 안의 Ctrl+F · H (찾기 · 바꾸기) · Ctrl+Z · Y 는 코드 편집 컨트롤이, 팩 스크립트의 Ctrl+Space · F12 · Shift+F12 · F2 · Ctrl+. 와
// hover · 서명 · 진단은 스크립트 편집 도움 (ScriptCodeAssist — ADR-0218 · 0219) 이 — 작업 공간은 프로젝트 파일에서 (IdeScriptIndex).

#include <filesystem>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "editor/gui/CommandPalette.hpp"
#include "editor/gui/DebuggerPanel.hpp"
#include "editor/gui/DockWorkspace.hpp"
#include "editor/gui/SettingsForm.hpp"
#include "editor/services/AutosaveService.hpp"
#include "editor/services/IdeLink.hpp"
#include "editor/services/ScriptDebugService.hpp"
#include "ide/gui/IdePanels.hpp"
#include "ide/services/IdeGit.hpp"
#include "ide/services/IdeProject.hpp"
#include "ide/services/IdeRun.hpp"
#include "ide/services/IdeScripts.hpp"
#include "ide/services/IdeSearch.hpp"
#include "ide/services/IdeSettings.hpp"

namespace sbx::ide::gui {

class IdeWorkspace {
public:
    enum : gui::DockPaneId { kExplorer = 1, kEditor = 2, kOutput = 3, kProblems = 4, kReferences = 5, kDebugger = 6, kChanges = 7, kTerminal = 8 };

    [[nodiscard]] static Expected<std::unique_ptr<IdeWorkspace>> create(const uihost::ITextMeasure& text);
    ~IdeWorkspace();
    IdeWorkspace(const IdeWorkspace&) = delete;
    IdeWorkspace& operator=(const IdeWorkspace&) = delete;

    // 배치 판 — 패널을 더하거나 빼면 올린다 (저장한 다른 판의 배치는 쓰지 않는다)
    static constexpr u32 kLayoutVersion = 4; // 2 = 디버거 패널 (ADR-0223), 3 = 변경 패널 (ADR-0237), 4 = 터미널 (ADR-0239)

    // 프로젝트 (폴더) 를 연다 — 열린 문서가 고친 채면 거절 (먼저 저장하거나 닫는다). 열면 최근 목록 맨 앞 (설정이 있으면 저장)
    Expected<void> openProject(const std::filesystem::path& dir);
    // 프로젝트를 닫고 시작 화면으로 — 고친 문서가 있으면 거절
    Expected<void> closeProject();
    // 새 Genesyra 프로젝트 (sbx new 와 같은 규칙 — 빈 월드) 를 만들고 연다. dir 은 없거나 비어 있어야
    Expected<void> newProject(const std::filesystem::path& dir, std::string_view gameId);
    Expected<void> openRecent(usize index); // 최근 목록의 그 차례 (없어진 폴더면 거절)

    // 최근 파일 · 열린 파일 (IDE-P4-09, ADR-0230) — 프로젝트마다 ide.json 의 그 최근 항목에 (연 파일 15 개 · 마지막 탭).
    //   파일 › 최근 파일 (없어진 파일은 열려다 목록에서 뺀다) · 이동 › 파일로 가기 (Ctrl+P — 열린 파일 → 최근 파일 → 프로젝트 파일, 이름 · 경로로 거르기).
    //   프로젝트를 다시 열면 마지막에 열려 있던 탭 · 지금 문서를 그대로 (설정 reopenFiles). 이름 바꾸기 · 옮기기는 목록도 따라가고 휴지통은 뺀다
    Expected<void> openRecentFile(usize index); // 이 프로젝트의 최근 파일 그 차례
    void openGoToFile(std::string query = {});  // 파일로 가기 (떠 있는 창 — 명령 팔레트 화면). 프로젝트가 없으면 아무 일 없음

    // 사용자 설정 (IDE-P3-07 · 08, ADR-0221) — 최근 프로젝트 · 테마 · 배치. file 이 비면 읽지도 쓰지도 않는다.
    // applyTheme = 설정의 테마를 쓴다 (명령줄 --theme 이 없을 때). 저장한 배치가 이 판이면 그 배치로
    void useSettings(std::filesystem::path file, bool applyTheme);
    Expected<void> saveSettings(); // 지금 배치 · 테마를 적어 저장
    [[nodiscard]] const services::IdeSettings& settings() const noexcept { return m_settings; }

    // 검사 · 빌드 · 실행 (IDE-P8, ADR-0222). 디스크의 프로젝트로 (저장하지 않은 문서는 알린다). Genesyra 프로젝트만
    void setBuild(std::filesystem::path engineAssets);                                  // 검사의 엔진 에셋 (sbx check 와 같게)
    void setRunner(editor::services::IProcessLauncher* launcher, services::IdeRunPaths paths); // 앱의 프로세스 런처 (없으면 실행 꺼짐)
    std::optional<editor::services::BuildReport> checkProject();                         // 검사 (이 스레드) — 문제 패널 · 출력
    bool buildProject();                                                                 // 빌드 (일꾼 스레드 — frame 이 보고를 받는다)
    Expected<void> runProject(services::IdeRunKind kind);
    void stopRun();
    [[nodiscard]] bool building() const noexcept { return m_build && m_build->running(); }
    [[nodiscard]] const std::optional<editor::services::BuildReport>& lastBuild() const noexcept { return m_lastBuild; }
    [[nodiscard]] const services::IdeRunner* runner() const noexcept { return m_runner.get(); }
    // 프로젝트 안 검색 · 바꾸기 (IDE-P4-07, ADR-0226) — 결과는 찾기 결과 패널 (누르면 그 자리). 바꾸기는 그 문서들을 고친 채 연다 (저장은 사용자가)
    services::IdeSearchResult findInProject(std::string_view query);
    Expected<usize> replaceInProject(std::string_view query, std::string_view replacement); // 바꾼 곳 (확인 없이 — 메뉴 길은 확인한다)
    [[nodiscard]] services::IdeSearchOptions& searchOptions() noexcept { return m_search; }

    // 명령 팔레트 (IDE-P3-09, ADR-0227) — Ctrl+Shift+P · F1. 항목은 지금 메뉴 (같은 이름 · 단축키 · 켜짐 — 최근 프로젝트까지) 를 펼친 것.
    // 고른 명령은 메뉴와 같은 길로 (다음 frame)
    void openPalette();
    [[nodiscard]] editor::gui::CommandPalette* palette() const;
    [[nodiscard]] const editor::services::CommandService& paletteCommands() const noexcept { return m_paletteCommands; }

    // 설정 화면 (IDE-P3-10, ADR-0228) — 파일 › 설정… · Ctrl+, · 빌드 › 실행 구성… (찾기 칸 "테스트 세션"). 떠 있는 창의 SettingsForm:
    // 테마 · 시작할 때 마지막 프로젝트 · 작업 복구 · 테스트 세션 (클라이언트 · 지연 · 흔들림 · 손실), 일 단추 = 최근 목록 비우기.
    // 확인할 때만 적용하고 설정 파일에 저장한다 (취소 · Esc · 밖 누르기 = 버리기)
    void openSettings(std::string query = {});
    [[nodiscard]] editor::gui::SettingsForm* settingsForm() const;
    // 시작할 때 마지막 프로젝트 다시 열기 (설정 reopenLast — 앱이 명령줄 --project 가 없을 때 부른다). 열었으면 true
    bool reopenLastProject();

    // 테스트 세션 구성 (ADR-0224) — 설정에 저장 (빌드 › 실행 구성… — 이제 설정 화면)
    Expected<void> setRunConfig(std::string_view text);
    [[nodiscard]] const services::IdeRunConfig& runConfig() const noexcept { return m_runConfig; }

    // 시작 화면 (프로젝트가 없을 때 탐색기 자리) 의 줄
    enum class StartAction : u8 { None, OpenFolder, NewProject, Recent };
    struct StartRow {
        StartAction action = StartAction::None;
        usize recent = 0;
    };
    [[nodiscard]] const std::vector<StartRow>& startRows() const noexcept { return m_startRows; }
    [[nodiscard]] const services::IdeProject* project() const noexcept { return m_project ? &*m_project : nullptr; }
    void refreshProject(); // 트리를 다시 읽는다

    // 탐색기 파일 조작 (IDE-P4-05, ADR-0220) — rel = 프로젝트 기준 (빈 글 = 맨 위). 이름 · 폴더를 묻지 않고 바로 (메뉴 · 키는 탐색기 칸에 묻고 이것을 부른다)
    Expected<std::string> createFile(std::string_view parentRel, std::string_view name);   // 새 rel (열린다)
    Expected<std::string> createFolder(std::string_view parentRel, std::string_view name); // 새 rel
    Expected<std::string> renameEntry(std::string_view rel, std::string_view newName);     // 열린 문서도 새 이름으로
    Expected<std::string> moveEntry(std::string_view rel, std::string_view destFolderRel);
    Expected<std::string> duplicateEntry(std::string_view rel);
    Expected<void> trashEntry(std::string_view rel); // .sandbox/trash 로 (되살릴 수 있다). 열린 문서는 닫는다
    // 탐색기 줄 → 그 항목 (폴더면 folder)
    struct ExplorerEntry {
        std::string rel;
        bool folder = false;
    };
    [[nodiscard]] const std::vector<ExplorerEntry>& explorerEntries() const noexcept { return m_explorerEntries; }
    [[nodiscard]] std::optional<usize> explorerRowOf(std::string_view rel) const;

    Expected<void> openFile(std::string_view rel); // 열고 편집기에 싣는다
    Expected<void> saveActive(bool force = false);
    Expected<usize> saveAll();                     // 저장한 수 (하나라도 실패하면 그 오류 — 나머지는 저장한다)
    Expected<void> closeActive(bool force = false);
    void activate(usize tab);
    [[nodiscard]] std::optional<services::IdeDocuments::DocId> activeDocument() const noexcept { return m_active; }
    [[nodiscard]] bool dirty(services::IdeDocuments::DocId id) const;
    [[nodiscard]] bool anyDirty() const;
    [[nodiscard]] services::IdeDocuments& documents() noexcept { return m_docs; }

    // 바깥 변경 (IDE-P4-04, ADR-0232) — 열린 문서의 디스크를 kDiskPollInterval 마다 (수정 시각 · 크기 — 바이트는 그것이 바뀌었을 때만)
    // · 창이 포커스를 얻을 때 (바이트까지) 살핀다. 고치지 않은 문서는 곧 다시 읽고 (설정 autoReload — 편집기에서는 한 되돌리기 단계),
    // 고친 문서는 고르기 (디스크의 것으로 다시 읽기 · 내 것으로 덮어쓰기 · 내 것 유지 — 탭에 표시). 지워진 파일은 글을 그대로 두고 탭에
    // 표시 (저장하면 다시 만들지 묻는다). 저장이 바깥 변경으로 거절되면 같은 고르기
    static constexpr f64 kDiskPollInterval = 1.0;
    void checkDisk(bool full = false);
    Expected<void> reloadFromDisk(services::IdeDocuments::DocId id); // 디스크의 것으로 (버린 고침은 편집기의 Ctrl+Z 로)
    // 알린 바깥 변경 (Changed · Missing — 다시 읽거나 저장하면 Same)
    [[nodiscard]] editor::services::DiskState diskState(services::IdeDocuments::DocId id) const;
    [[nodiscard]] bool diskChoiceOpen() const noexcept;
    // Studio ↔ IDE 연결 (IDE-P10-01, ADR-0235) — dir (보통 <사용자 설정 폴더>/ipc) 에 이 IDE 를 알리고 받은 편지함을 연다. frame 이
    // kIdeLinkPollInterval 마다 기록을 새로 쓰고 (프로젝트 · heartbeat) 받은 "파일 열기" 요청을 처리한다 (지금 프로젝트 안의 파일만)
    static constexpr f64 kIdeLinkPollInterval = 0.25;
    Expected<void> useIdeLink(std::filesystem::path dir);
    [[nodiscard]] const editor::services::IdeLinkEndpoint* ideLink() const noexcept { return m_link ? &*m_link : nullptr; }
    void pollIdeLink();
    // 그 파일의 줄 · 칸으로 (1 부터 — 0 은 처음) — 열려 있지 않으면 연다
    void goToLine(const std::string& rel, u32 line, u32 column);
    // Git 상태 (IDE-P11-01, ADR-0237) — 읽기만. run = git 을 띄우는 함수 (앱 — runProcess). 프로젝트를 열 때 · 저장 · 파일 조작 · 새로 고침 ·
    // 창 포커스 때 다른 스레드에서 읽고 (refreshGit), 끝나면 frame 이 "변경" 패널 · 탐색기 표시 · 상태 표시줄에 (읽는 중이면 끝난 뒤 한 번 더)
    void setGitRunner(services::IdeGitRun run);
    void refreshGit();
    [[nodiscard]] const services::IdeGitStatus& git() const noexcept { return m_git; }
    [[nodiscard]] bool gitBusy() const noexcept { return m_gitJob.valid(); }
    void waitGit(); // 시험 — 읽기 · 쓰기가 끝날 때까지 기다려 적용 (다시 읽기도)
    // Git 쓰기 (ADR-0239) — 프로젝트 기준 경로들을 stage · stage 취소, 메시지로 commit. 다른 스레드 · 끝나면 출력에 결과와 다시 읽기
    bool gitStage(std::vector<std::string> paths);
    bool gitUnstage(std::vector<std::string> paths);
    bool gitCommit(std::string message);
    [[nodiscard]] bool gitOpBusy() const noexcept { return m_gitOp.valid(); }
    // 터미널 (IDE-P11-01, ADR-0239) — 프로젝트 폴더에서 셸 명령 하나 (ideShellArgs) 를 띄우고 출력을 터미널 패널에. 돌고 있으면 거절.
    // 표준 입력은 없다 (대화형 프로그램 · PTY 는 [계획]). stopTerminal = 강제로 끝낸다
    bool runTerminal(std::string command);
    void stopTerminal();
    [[nodiscard]] bool terminalRunning() const noexcept;
    [[nodiscard]] IdeListPanel& terminal() noexcept { return *m_terminal; }
    // 서식 맞추기 (IDE-P7-03, ADR-0234) — 지금 GenesyraScript 문서를 script::formatSource 로 (바뀐 줄만 한 되돌리기 단계). 문법 오류 ·
    // 읽기만 · 다른 종류면 하지 않고 출력에 까닭. 맞췄거나 이미 맞으면 true
    bool formatActive();

    void log(std::string line);                         // 출력 패널 (최근 2,000 줄)
    void problem(std::string where, std::string what);  // 문제 패널 (저장 실패 · 검사 실패 …)
    void clearProblems();

    // 시각 (초 — 앱 시작부터). 진단은 입력이 멈추고 300 ms 뒤 (ScriptAssist — Studio 와 같은 지연), hover 는 0.35 초. 시험은 시각을 직접 준다
    void setTime(f64 seconds) noexcept {
        m_now = seconds;
        m_editor->assist().setTime(seconds);
    }
    // 지금 문서의 진단 (팩 스크립트만 — 마지막 분석)
    [[nodiscard]] const std::vector<editor::ScriptMark>& diagnostics() const noexcept { return m_editor->assist().marks(); }
    [[nodiscard]] u64 analyses() const noexcept { return m_editor->assist().analyses(); }
    [[nodiscard]] const services::IdeScriptIndex& scripts() const noexcept { return m_scripts; }
    // 지금 문서의 스크립트 작업 공간 (text = 편집 중인 글 — 열린 다른 문서의 저장 안 한 글도). 팩 스크립트가 아니면 nullopt
    [[nodiscard]] std::optional<editor::ScriptWorkspace> scriptWorkspace(std::string_view text) const;
    // 찾기 결과 패널의 줄 (참조) — 누르면 그 파일 · 자리로
    struct Location {
        std::string rel;
        usize offset = 0;
    };
    [[nodiscard]] const std::vector<Location>& locations() const noexcept { return m_locations; }

    void setTheme(editor::services::StudioTheme theme);
    void setScale(f32 scale) { m_dock->setScale(scale); }
    void setClipboard(const uihost::Clipboard& clipboard) { m_dock->setClipboard(clipboard); }

    void feed(std::span<const platform::PlatformEvent> events); // 창이 포커스를 얻으면 다음 frame 에 바깥 변경을 바이트까지 살핀다
    // 한 frame — 메뉴 · 단축키의 일을 하고, 모델을 패널에 주고, 배치 · 그리기
    Expected<const editor::gui::WorkspaceDraw*> frame(gui::LayoutSize logical);

    [[nodiscard]] std::string title() const;     // 창 제목 — "GenesyraIDE — <프로젝트> — <문서>●"
    // 끝내기 (IDE-P4-08, ADR-0225) — 고친 문서가 없으면 곧, 있으면 고르기 (모두 저장하고 끝내기 · 저장하지 않고 끝내기 · 취소 — 맥락 메뉴).
    // Ctrl+Q · 파일 › 끝내기 · 창 닫기 (앱이 CloseRequested 에 부른다). quitRequested = 끝내도 된다 (골랐다)
    void requestQuit();
    [[nodiscard]] bool quitRequested() const noexcept { return m_quit; }
    [[nodiscard]] bool quitConfirmOpen() const noexcept { return m_quitAsked && !m_quit; }
    [[nodiscard]] bool quitDiscarded() const noexcept { return m_quitDiscard; } // 저장하지 않고 끝내기를 골랐다

    // 작업 복구 (ADR-0225) — Studio 의 AutosaveService (문서 부분): 저장하지 않은 문서의 글을 root/<프로젝트 해시>/ 에 (바뀌었을 때만,
    // kRecoveryInterval 마다). 깨끗이 끝나지 않은 복구본이 있으면 프로젝트를 열 때 제안 — 복구 = 그 글로 문서를 연다 (고친 채, 디스크는 그대로).
    // root 가 비면 꺼짐 (헤드리스 시험 · --no-settings)
    static constexpr f64 kRecoveryInterval = 3.0;
    void useRecovery(std::filesystem::path root);
    [[nodiscard]] bool recoveryPending() const;
    Expected<usize> restoreRecovery(); // 연 문서 수
    void discardRecovery();
    // 앱이 끝날 때 — 고친 문서가 남았으면 (헤드리스 frame 끝 · 강제) 복구본에 남기고, 아니면 깨끗이 (다음 시작에 제안하지 않는다)
    void finish();

    [[nodiscard]] editor::gui::DockWorkspace& dock() noexcept { return *m_dock; }
    [[nodiscard]] IdeListPanel& explorer() noexcept { return *m_explorer; }
    [[nodiscard]] IdeEditorPanel& editor() noexcept { return *m_editor; }
    [[nodiscard]] IdeListPanel& output() noexcept { return *m_output; }
    [[nodiscard]] IdeListPanel& problems() noexcept { return *m_problems; }
    [[nodiscard]] IdeListPanel& references() noexcept { return *m_references; }
    [[nodiscard]] IdeListPanel& changes() noexcept { return *m_changes; } // 변경 (Git — ADR-0237)
    [[nodiscard]] editor::gui::DebuggerPanel& debugger() noexcept { return *m_debugger; }
    // 스크립트 디버거 (IDE-P9-01, ADR-0223) — Studio 와 같은 ScriptDebugService (리플레이 재생 · 중단점 · 단계). Genesyra 프로젝트의 worlds/ 기록
    [[nodiscard]] editor::services::ScriptDebugService& debugService() noexcept { return *m_debug; }
    // 지금 문서 (팩 스크립트) 의 그 줄 (0 부터) 중단점 — F9 · 줄 번호 칸 왼쪽 끝. 팩 스크립트가 아니면 false
    bool toggleBreakpoint(usize line);
    [[nodiscard]] IdeStatusBar& statusBar() noexcept { return *m_status; }
    [[nodiscard]] const std::vector<gui::MenuBarItem>& menus() const noexcept { return m_menus; }

private:
    enum class Command : u32 {
        Save = 1, SaveAll, Close, Refresh, Quit, Find, Replace, ShowExplorer, ShowEditor, ShowOutput, ShowProblems,
        ThemeDark, ThemeLight, ThemeHighContrast, Complete, Definition, References, Rename, QuickFix, ShowReferences,
        // 탐색기 (맥락 메뉴 · 파일 메뉴 — ADR-0220). 대상은 m_target (맥락을 연 줄 — 없으면 맨 위)
        OpenEntry, NewFile, NewFolder, RenameEntry, MoveEntry, DuplicateEntry, TrashEntry,
        // 시작 · 프로젝트 (ADR-0221)
        OpenFolder, NewProject, CloseProject, ForgetRecent,
        // 검사 · 빌드 · 실행 (ADR-0222)
        Check, Build, Run, RunSession, StopRun,
        // 디버거 (ADR-0223)
        ShowDebugger, ToggleBreakpoint,
        // 실행 구성 (ADR-0224)
        EditRunConfig,
        // 끝내기 · 복구 (ADR-0225)
        QuitSaveAll, QuitDiscard, QuitCancel, RecoverRestore, RecoverDiscard,
        // 프로젝트 안 검색 · 바꾸기 (ADR-0226)
        FindInProject, ReplaceInProject, SearchCase, SearchWord, ReplaceApply, ReplaceCancel,
        // 명령 팔레트 (ADR-0227)
        ShowPalette,
        // 설정 화면 (ADR-0228)
        Settings,
        // 툴바 (ADR-0229)
        ToggleToolbar,
        // 최근 파일 · 파일로 가기 (ADR-0230)
        GoToFile, ClearRecentFiles,
        // 바깥 변경 (ADR-0232)
        DiskReload, DiskOverwrite, DiskKeep,
        // 서식 맞추기 (ADR-0234)
        FormatDocument,
        // Git (ADR-0237 · 0239)
        ShowChanges, GitRefresh, GitStage, GitUnstage, GitStageAll, GitCommit,
        // 터미널 (ADR-0239)
        ShowTerminal, TerminalRun, TerminalStop, About
    };

    IdeWorkspace() = default;
    bool globalKey(const gui::KeyEvent& k);
    void run(Command c);
    void syncEditor();      // 편집기 글을 실린 문서로 (저장 · 문서 바꾸기 · 닫기 전에)
    void rememberSession(bool save); // 지금 탭 · 문서를 이 프로젝트의 최근 항목에 (save = 설정 파일까지)
    void restoreSession();           // 이 프로젝트의 마지막 탭을 다시 연다 (reopenFiles — 없어진 파일은 빼고)
    void stashView(); // 편집기에 실린 문서의 상태를 m_views 에 (ADR-0231)
    void loadActive();      // 실린 문서를 편집기로 (없으면 시작 글)
    void refreshExplorer();
    void startActivate(usize row);              // 시작 화면 줄 누르기
    void startCommand(Command c);               // 폴더 열기 · 새 프로젝트 — 탐색기 칸에 묻는다
    [[nodiscard]] std::filesystem::path suggestFolder(std::string_view leaf) const; // 최근 프로젝트의 부모 / leaf
    void openExplorerContext(std::optional<usize> row); // 맥락 메뉴 — 그 줄 (없으면 맨 위) 의 일
    bool explorerKey(const gui::KeyEvent& k);           // F2 · Delete
    void explorerCommand(Command c);                    // 맥락 · 파일 메뉴의 일 — 이름이 필요하면 탐색기 칸에 묻는다
    [[nodiscard]] std::string targetFolder() const;     // 새 파일 · 새 폴더가 들어갈 폴더 (대상이 파일이면 그 폴더)
    // rel 과 그 아래의 열린 문서를 닫는다 (고친 것이 있으면 거절). 닫은 것 = (rel, 지금 문서였나)
    Expected<std::vector<std::pair<std::string, bool>>> closeDocsUnder(std::string_view rel, std::string_view why);
    void reopenMoved(const std::vector<std::pair<std::string, bool>>& closed, std::string_view from, std::string_view to);
    void afterFileChange(std::string_view selectRel); // 트리 · 팩 다시 읽기, 그 줄 고르기
    Expected<std::string> moveOrRename(std::string_view rel, const std::function<Expected<std::string>(const std::filesystem::path&)>& op,
                                       std::string_view what);
    void loadActiveOrLast(); // 지금 문서가 닫혔으면 마지막 탭
    void refreshTabs();
    void refreshStatus();
    void refreshMenu();     // 메뉴 바 · 툴바 (같은 명령 · 켜짐)
    void layoutDefault();
    void showDiagnostics(); // 문제 패널의 진단 줄 (밑줄은 스크립트 편집 도움이)
    void refreshProblems();
    void goTo(const std::string& rel, usize offset);
    void showBuildReport(const editor::services::BuildReport& r);
    void pumpRunner();             // 끝난 프로세스 · 새 로그 줄 → 출력
    [[nodiscard]] bool canBuild() const; // 열린 Genesyra 프로젝트
    void warnUnsaved(std::string_view what);
    void showDebugLocation(const editor::services::DebugLocation& at); // [편집기에서 보기] — 팩 id · 팩 안 경로 → 프로젝트 파일 · 줄
    void syncDebugMarks();                                              // 지금 문서의 중단점 · 멈춘 줄 → 편집기 줄 번호 칸
    void attachDebugger();                                              // 프로젝트를 열고 닫을 때 — 기록 · 콘텐츠 폴더
    void pumpRecovery();                                                // 바뀐 저장 안 한 글을 복구본에
    [[nodiscard]] services::IdeUnsaved allUnsaved();                    // 지금 문서 (편집기 글) 와 열린 다른 문서의 저장 안 한 글
    [[nodiscard]] std::string searchSeed() const;                       // 찾기 칸의 처음 글 — 고른 한 줄 · 캐럿의 이름 · 지난 말
    void startProjectSearch(bool replace);                              // 찾기 결과 칸에 묻는다
    void applyReplace();
    void dispatch(u32 commandId); // 메뉴 · 팔레트의 명령 id → 일 (최근 프로젝트 id 도)
    void offerDiskChoice(services::IdeDocuments::DocId id, editor::services::DiskState state); // 고친 문서의 바깥 변경 · 저장 거절
    void noteSaveRefusal(services::IdeDocuments::DocId id);                                     // 저장 실패가 바깥 변경이면 알린다
    void offerRecovery();                                               // 복구 제안 (맥락 메뉴 · 출력)
    [[nodiscard]] gui::LayoutPoint menuPoint() const;                   // 고르기 메뉴 자리 — 편집기 가운데
    [[nodiscard]] std::string explorerDropFolder(std::optional<usize> to) const; // 끌어다 놓은 자리 → 폴더 (빈 곳 = 맨 위)
    void assistAction(editor::gui::ScriptCodeAssist::Action a); // 메뉴 — 편집기로 포커스 후 그 일
    [[nodiscard]] services::IdeUnsaved unsavedOthers() const;    // 열린 다른 문서의 저장 안 한 글
    void showReferences(std::string symbol, const editor::ScriptWorkspace& ws, std::vector<editor::gui::ScriptRefLine> refs);
    // F2 의 다른 파일 — 모두 열 수 있어야 (설치 패키지 · 모르는 팩이면 거절) 고친 글을 문서에 (저장은 사용자가)
    bool renameOthers(const editor::ScriptWorkspace& ws, const std::map<usize, std::string>& edited);

    std::unique_ptr<IdeContext> m_ctx;
    std::unique_ptr<editor::gui::DockWorkspace> m_dock;
    IdeListPanel* m_explorer = nullptr;
    IdeEditorPanel* m_editor = nullptr;
    IdeListPanel* m_output = nullptr;
    IdeListPanel* m_problems = nullptr;
    IdeListPanel* m_references = nullptr;
    editor::gui::DebuggerPanel* m_debugger = nullptr;
    std::unique_ptr<editor::services::ScriptDebugService> m_debug;
    IdeStatusBar* m_status = nullptr;

    std::optional<services::IdeProject> m_project;
    std::vector<ExplorerEntry> m_explorerEntries; // 탐색기 줄 → 항목
    std::optional<ExplorerEntry> m_target;        // 맥락 메뉴 · F2 · Delete 의 대상 (없으면 맨 위)
    std::vector<StartRow> m_startRows;            // 시작 화면 줄 (프로젝트가 없을 때)
    std::optional<usize> m_targetRecent;          // 시작 화면 맥락 메뉴의 최근 차례
    services::IdeSettings m_settings;
    std::filesystem::path m_engineAssets;
    std::unique_ptr<services::IdeBuild> m_build; // 처음 검사 · 빌드에 만든다 (카탈로그)
    std::optional<editor::services::BuildReport> m_lastBuild;
    editor::services::IProcessLauncher* m_launcher = nullptr;
    services::IdeRunPaths m_runPaths;
    std::unique_ptr<services::IdeRunner> m_runner;
    services::IdeRunConfig m_runConfig;
    services::IdeDocuments m_docs;
    std::vector<services::IdeDocuments::DocId> m_order; // 탭 차례
    std::optional<services::IdeDocuments::DocId> m_active;
    bool m_activeEdited = false; // 편집기 글이 실린 문서와 다르다 (syncEditor 전)
    // 문서마다 편집 상태 (IDE-P5-03, ADR-0231) — 편집기에 실린 문서 (m_loaded) 밖의 열린 문서들. loadActive 가 꺼내 두고 다시 싣는다
    std::optional<services::IdeDocuments::DocId> m_loaded;
    std::map<services::IdeDocuments::DocId, editor::gui::CodeEditorView> m_views;
    std::map<std::string, editor::gui::CodeEditorView> m_movedViews; // 이름 바꾸기 · 옮기기로 닫았다 다시 여는 문서의 것 (옛 경로)
    std::vector<IdeRow> m_outputRows;
    struct Problem {
        std::string rel;
        std::optional<usize> offset; // 진단 자리 (바이트) — 저장 실패는 없다
        IdeRow row;
        std::optional<std::pair<u32, u32>> lineCol; // 검사 문제의 "줄:칸" (1 부터)
    };
    std::vector<Problem> m_buildProblems; // 마지막 검사 · 빌드의 문제 (다시 검사할 때까지)
    std::vector<Problem> m_saveProblems; // 저장 · 검사 실패 (지울 때까지)
    std::vector<Problem> m_diagProblems; // 지금 문서의 진단 (분석마다 다시)
    std::vector<Problem> m_problemList;  // 패널 차례 = 진단 → 저장 실패
    std::vector<Location> m_locations; // 찾기 결과 패널 줄
    services::IdeScriptIndex m_scripts;
    f64 m_now = 0;
    std::vector<gui::MenuBarItem> m_menus;
    bool m_quit = false;
    bool m_quitAsked = false;   // 끝내기 고르기를 열었다
    bool m_quitDiscard = false; // 저장하지 않고 끝내기 — 복구본도 버린다
    std::unique_ptr<editor::services::AutosaveService> m_autosave;
    f64 m_lastRecovery = 0;
    u64 m_recoverySig = 0; // 마지막으로 복구본에 쓴 글들의 지문 (같으면 다시 쓰지 않는다)
    services::IdeSearchOptions m_search;            // 지난 말 · 대소문자 · 낱말 단위
    std::optional<services::IdeReplacePlan> m_replacePlan; // 확인을 기다리는 바꾸기
    std::string m_replaceFrom, m_replaceTo;
    editor::services::CommandService m_paletteCommands; // 팔레트를 열 때 메뉴에서 만든다 (열린 동안 팔레트가 빌린다)
    std::optional<u32> m_paletteCommand;                // 팔레트가 고른 명령 (frame 이 메뉴와 같이)
    std::optional<std::string> m_paletteFile;           // 파일로 가기가 고른 파일 (frame 이 연다)
    editor::gui::CommandPalette* m_palette = nullptr;   // 열린 팔레트 (작업 공간의 떠 있는 창이 갖는다)
    editor::gui::SettingsForm* m_settingsForm = nullptr; // 열린 설정 화면 (같은 떠 있는 창)
    // 바깥 변경 (ADR-0232)
    std::map<services::IdeDocuments::DocId, editor::services::DiskState> m_disk; // 알린 것 (Changed · Missing) — 바뀔 때만 다시 알린다
    std::optional<services::IdeDocuments::DocId> m_diskChoice; // 고르기를 연 문서 (메뉴가 닫히면 잊는다)
    f64 m_lastDiskPoll = 0;
    std::optional<editor::services::IdeLinkEndpoint> m_link; // Studio 연결 (ADR-0235)
    // Git (ADR-0237)
    IdeListPanel* m_changes = nullptr;
    services::IdeGitRun m_gitRun;
    std::future<services::IdeGitStatus> m_gitJob;
    std::filesystem::path m_gitRoot; // 읽는 중인 프로젝트 (바뀌었으면 결과를 버린다)
    bool m_gitAgain = false;
    services::IdeGitStatus m_git;
    std::future<std::pair<std::string, Expected<services::IdeProcessOutput>>> m_gitOp; // 쓰기 하나 (이름, 결과)
    std::optional<usize> m_changeTarget; // 변경 패널 맥락 메뉴의 줄
    void pumpGit();
    void refreshChanges();
    bool startGitOp(std::string label, std::vector<std::string> argv);
    void openChangesContext(std::optional<usize> row);
    // 터미널 (ADR-0239)
    IdeListPanel* m_terminal = nullptr;
    std::unique_ptr<services::IdeRunner> m_term;
    std::vector<IdeRow> m_termRows;
    usize m_termRuns = 0;
    std::filesystem::path m_termDir; // 이 작업 공간 (IDE 창) 만의 터미널 로그 폴더 — 처음 명령 때 만든다
    void termLine(std::string text, IdeTone tone);
    void pumpTerminal();
    void promptTerminal();
    f64 m_lastLinkPoll = -1.0;
    bool m_diskFull = false; // 다음 살피기는 바이트까지 (창 포커스)
};

} // namespace sbx::ide::gui
