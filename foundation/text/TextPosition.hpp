#pragma once
// 텍스트 위치 계약 (v0.9 NG-05 — docs/27-SCRIPT-IDE.md 9장, ADR-0128). 위치의 정본은 UTF-8 바이트 offset 이다 — 단위가
// 다른 쪽 (컴파일러 진단 · 줄 표 = (줄, 코드 포인트 열), LSP = UTF-16 code unit, 화면 = 글리프 폭) 은 모두 이 파일의
// 함수로 offset 과 오간다 (변환하는 곳이 하나).
//
//   줄      1 부터. 줄 끝 = LF · CRLF (하나) · CR · U+2028 · U+2029 — GenesyraScript 렉서와 같다 (JS 의 줄 끝)
//   열      1 부터. 단위 = ColumnUnit (코드 포인트 · UTF-16 · 화면 칸). 잘못된 UTF-8 바이트는 U+FFFD 하나 (바이트 하나)
//   화면 칸 한글 · 한자 · 전각 · 그림 문자 2, 결합 문자 · 한글 중성 · 종성 자모 · 너비 없는 글자 0, 그 밖 1
//   (탭은 1 — 표시하는 쪽이 정한다). 표시에만 쓴다 — 저장 · 진단에 쓰지 않는다
//   줄 끝 보존 — 읽은 그대로 둔다. 편집기가 넣은 LF 를 파일의 줄 끝으로 되돌릴 때 applyLineEnding
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/text/TextPosition.hpp>
#include "foundation/types/Types.hpp"
namespace sbx::text {
using namespace axiontela::text; // text 하위 이름공간 전체 (Sandbox 쪽에 같은 이름의 선언이 없다)
} // namespace sbx::text
