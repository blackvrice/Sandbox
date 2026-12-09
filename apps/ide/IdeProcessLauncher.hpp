#pragma once
// GenesyraIDE 의 프로세스 런처 (IDE-P8-02, ADR-0222) — IDE 서비스의 IdeRunner (프로세스를 모른다) 가 쓰는 IProcessLauncher 를
// GenesyraProcess 의 spawnProcess 로. 출력은 계획의 로그 파일로. 런처가 없어지면 남은 자식을 끝낸다 (ChildProcess 소멸자 — Windows 는
// Job 객체로 IDE 가 충돌해도). Studio 의 apps/client/studio/ProcessLauncher 와 같은 일 — [계획] 둘을 한 곳으로 (IDE 는 클라이언트를 링크하지
// 않는다)

#include <map>
#include <memory>

#include "editor/services/TestService.hpp"
#include "platform/process/Process.hpp"

namespace sbx::ide {

class IdeProcessLauncher final : public editor::services::IProcessLauncher {
public:
    Expected<u32> launch(const editor::services::TestLaunch& spec) override;
    std::optional<int> exitCode(u32 handle) override;
    void stop(u32 handle) override;

private:
    std::map<u32, std::unique_ptr<proc::ChildProcess>> m_children;
    u32 m_next = 1;
};

} // namespace sbx::ide
