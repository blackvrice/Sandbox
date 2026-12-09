// sbx — 게임 프로젝트 도구 (v0.2 M1-T4, ADR-0043 — docs/18-PLATFORM.md 5장). 명령 구현은 SbxCli.cpp (GenesyraCliCore — 플랫폼
// 명령줄 sandbox 와 같이, APP-E-03 · ADR-0245).
//
//   sbx new MyGame --id studio.mygame --from ecosystem_small    템플릿에서 새 프로젝트
//   sbx check MyGame                                            프로젝트 검사 (오류면 종료 코드 1)
//   sbx build MyGame                                            게임 패키지 (v0.2 M5-T2) — check 는 .sbpkg 도
//   sbx doctor MyGame · sbx report                              진단 · 충돌 보고 묶음 보기 (v0.5 M1-T2)
#include <string>
#include <string_view>
#include <vector>

#include "foundation/io/Console.hpp"
#include "tools/sbx/SbxCli.hpp"

int main(int argc, char** argv) {
    sbx::console::useUtf8Output();
    const std::vector<std::string> argStore = sbx::console::utf8Arguments(argc, argv);
    const std::vector<std::string_view> args(argStore.begin() + (argStore.empty() ? 0 : 1), argStore.end());
    return sbx::tool::runSbxCli(args, "sbx");
}
