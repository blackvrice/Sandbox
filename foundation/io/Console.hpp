#pragma once
// 콘솔 인코딩. 도구·서버의 메시지는 UTF-8(한국어)이다.
// Windows 콘솔(PowerShell·cmd)의 기본 코드 페이지는 cp949 라서 그대로 쓰면 글자가 깨진다 → 출력 코드 페이지를
// UTF-8(65001)로 바꾼다. 다른 OS 에서는 아무것도 하지 않는다. 프로세스 시작 때 한 번 부른다.
// 명령줄 인자도 같다: Windows 의 main(argc, argv) 는 시스템 코드 페이지(cp949)로 바뀐 바이트라 한글 이름 · 경로가
// UTF-8 이 아니다 (UTF-8 로 못 바꾸는 글자는 '?') → utf8Arguments 가 UTF-16 명령줄에서 다시 만든다 (Phase 10B).
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/platform/Console.hpp>
namespace sbx::console {
using axiontela::platform::useUtf8Output;
using axiontela::platform::utf8Arguments;
} // namespace sbx::console
