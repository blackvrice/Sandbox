#pragma once
// GenesyraScript — 언어 (컴파일러 · 검증기 · VM · SDK 생성기) 는 Semantoryta 바이너리 패키지 (Semantoryta::SandboxScriptLanguage,
// 헤더 <semantoryta/sbs/…>) 이고, 이 저장소는 게임 API 표 (호스트 함수 · 불투명 타입 · 콜백 · 엔진 컴포넌트) 만 갖는다
// (script/profile, ADR-0300).
//
// 옛 이름 sbx::script::{lang,vm,api,sdk,bc} 는 그대로 쓴다 — 아래 using-directive 가 semantoryta::sbs 를 sbx::script 로
// 보이게 한다. 그래서 이 저장소 안에서 sbx::script::{lang,vm,api,sdk,bc,utf8} 이름의 네임스페이스를 새로 열지 않는다
// (열면 그 이름이 Semantoryta 쪽을 가린다).
#include <semantoryta/sbs/api/ApiProfile.hpp>

namespace sbx::script {
using namespace ::semantoryta::sbs;
} // namespace sbx::script

namespace sbx::scriptprofile {

// Genesyra 게임 API 프로필 — 프로그램이 시작할 때 (정적 초기화) Semantoryta 에 한 번 등록된다 (GenesyraScript 를 링크한
// 모든 실행 파일 — CMake 가 이 번역 단위를 통째로 링크한다). 첫 컴파일 전에 다른 프로필이 이미 쓰였으면 시작을 멈춘다.
[[nodiscard]] const ::semantoryta::sbs::api::ApiProfile& genesyraApiProfile() noexcept;

} // namespace sbx::scriptprofile
