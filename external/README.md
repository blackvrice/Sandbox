# external/

Vendored 서드파티. 버전 업그레이드는 단독 커밋으로 하고 이 표를 갱신합니다 ([docs/15-BUILD.md](../docs/15-BUILD.md) 5장).
각 라이브러리의 LICENSE 파일을 지우지 않습니다.

| 라이브러리     | 버전                                               | 출처                                                                                                                                                                                       | 파일                                                                                                                                                                        | 사용처                                                                                                                |
|----------------|----------------------------------------------------|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------|-----------------------------------------------------------------------------------------------------------------------|
| doctest        | v2.5.0 (d44d4f6, 2026-03-28)                       | https://github.com/doctest/doctest                                                                                                                                                         | `doctest/doctest.h`, `doctest/LICENSE.txt`                                                                                                                                  | SandboxTests (`sbx_doctest`)                                                                                          |
| nlohmann/json  | v3.12.0 (55f9368, 2025-04-11 릴리스 태그)          | https://github.com/nlohmann/json                                                                                                                                                           | `nlohmann_json/include/nlohmann/json.hpp`, `json_fwd.hpp`, `LICENSE.MIT`                                                                                                    | SandboxCore (`nlohmann_json::nlohmann_json`, `JSON_USE_IMPLICIT_CONVERSIONS=0`)                                       |
| stb            | stb_image v2.30 · stb_image_write v1.16 (f58f558)  | https://github.com/nothings/stb                                                                                                                                                            | `stb/stb_image.h`, `stb/stb_image_write.h`, `stb/LICENSE` (MIT 또는 공개 도메인 — 헤더 끝과 같은 글)                                                                        | SandboxRender (`sbx_stb`, 구현은 `render/asset/StbImpl.cpp` 한 곳, PNG 만 · stdio 없음)                               |
| SPIRV-Cross    | 1.4.304.1 (Vulkan SDK 1.4.304.1 태그)              | https://github.com/KhronosGroup/SPIRV-Cross — 이 사본은 Debian `spirv-cross_2021.01.15+1.4.304.1.orig.tar.gz` (SHA256 7c9ffa18…57b7e43 = 서명된 .dsc 값), 소스 수정 없음                   | `spirv-cross/spirv_{cross,parser,cross_parsed_ir,cfg,glsl,msl}.{cpp,hpp}` · 공용 헤더 · `spirv.hpp`, `LICENSE`, `LICENSES/` (Apache-2.0 또는 MIT)                           | 빌드 도구 `sbx_msl` (`sbx_spirv_cross`, SBX_SHADER_MSL) — 엔진 실행 파일에는 들어가지 않는다, ADR-0035                |

타깃 정의는 `external/CMakeLists.txt`.

Graphics SDK · GraphicsUI (+ Vulkan-Headers) 는 여기 소스로 두지 않는다 — 업스트림이 만든 Windows x64 바이너리 패키지 (GitHub Release,
고정 이름 · SHA-256) 를 구성이 받아 `.cache/graphics/` 에 푼다 (`cmake/SbxGraphicsPackage.cmake`, [ADR-0291](../docs/adr/0291-graphics-binary-package.md)).
라이선스는 패키지 안 `share/GraphicsSDK/LICENSE` · `share/GraphicsSDK/third_party/Vulkan-Headers/LICENSE.md` · `share/GraphicsUI/LICENSE` ·
`share/GraphicsUI/THIRD_PARTY_NOTICES.md` · `share/licenses/GraphicsUI/UNICODE-LICENSE.txt`.

ENet (1.3.18, MIT) 도 여기 소스로 두지 않는다 — Nexoryta 네트워크 SDK 바이너리 패키지 (GitHub Release, `nexoryta.lock.json` 의
판 · SHA-256) 안에 정적 라이브러리로 들어 있다 (`network/CMakeLists.txt`, [ADR-0293](../docs/adr/0293-nexoryta-network-package.md)).
라이선스는 패키지 안 `LICENSE` (Nexoryta, MIT) · `THIRD_PARTY_NOTICES.md` (ENet MIT 전문).
