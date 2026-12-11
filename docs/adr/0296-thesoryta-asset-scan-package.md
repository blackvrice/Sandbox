# ADR-0296. 에셋 DB 훑기 엔진을 Thesoryta 바이너리 패키지로 — 옛 걷기 · 해시 · 짝짓기 코드 삭제

- 상태: **Accepted** · 날짜: 2026-12-10
- 관련: [ADR-0090](0090-asset-database-stable-id-sidecar-meta.md) (에셋 DB · .meta), [ADR-0292](0292-axiontela-foundation-package.md) ·
  [ADR-0293](0293-nexoryta-network-package.md) · [ADR-0294](0294-serivexa-binary-codec-package.md) (같은 방식: 고정 판 · SHA-256 · 바이너리 ·
  Axiontela 판 맞춤), [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md) (Windows 만 CI), 문서 [26-ASSET-PIPELINE](../26-ASSET-PIPELINE.md) A2,
  [15-BUILD](../15-BUILD.md) 5.5

## 맥락

프로젝트 에셋 DB (`core/asset/AssetDatabase.cpp` — `scanProjectAssets` · `importAssets` · `assignNewAssetId`) 의 훑기는 게임과 무관한 일
(폴더 걷기 · 링크 거절 · 크기 한계 · SHA-256 · 사이드카 짝짓기 · 같은 id 의 사본/충돌 판정 · 짝 없는 사이드카) 이다. 이것을 독립 에셋 SDK
[Thesoryta](https://github.com/blackvrice/Thesoryta) v0.1.0 (2026-12-10 릴리스, Axiontela 0.1.0 위 — EXACT) 의 `thesoryta::scanDirectory`
로 옮긴다. Thesoryta 는 외부 사이드카 훅 (`ScanOptions::externalSidecar` · `extraSidecarSuffixes`) 으로 Genesyra 의 `.meta` JSON 을 그대로
읽을 수 있게 만들어졌다 (Thesoryta docs/MIGRATION.md 1장).

## 결정

1. **Thesoryta 가 훑기의 유일한 구현이다.** 옛 걷기 · 해시 · 짝짓기 · 충돌 판정 코드를 지우고 `scanImpl` 이 `thesoryta::scanDirectory`
   (가상 루트 `assets://`, 숨김 이름 무시 없음, 원본 64 MiB · 파일 수 32768 한계) 를 부른다. `.meta` 는 외부 사이드카 훅에서 Genesyra 의
   `parseAssetMeta` 로 읽는다 — **`.meta` 형식 · id · importer · 라벨은 그대로**, 프로젝트 파일은 하나도 바뀌지 않는다.
2. Genesyra 에 남는 것 (게임 · 프로젝트 규칙): `.meta` JSON 읽기/정규형 쓰기, 문제 코드와 글 A1 ~ A5 (S 코드에서 옮김 — S1→A1 (.meta 경로),
   S2→A2, S3→A3 (id 마다 하나, 다른 내용의 두 경로를 적는다), S4→A4, S5→A5 (오류), S6→사본), 프로젝트 경로 규칙 (`checkRelativePath` —
   Thesoryta 의 이식성 규칙보다 좁다: 공백 등) · 대소문자 겹침, 사본의 라벨 합치기, `assets/groups.json` 제외, 새 id 의 겹침 검사 ·
   `.meta` 쓰기. `randomAssetId` 는 `thesoryta::AssetId::generate` (OS 난수 128 비트).
3. **기본 PACKAGE** — `thesoryta.lock.json` 의 판 (EXACT) · 플랫폼 URL · SHA-256 으로 받아 `THESORYTA_CACHE_DIR` 에 두고 `find_package`
   (`cmake/ThesorytaDependency.cmake` — Thesoryta 패키지 `lib/cmake/Thesoryta/consumer/` 의 사본). SYSTEM · SOURCE 는 `SBX_THESORYTA_MODE`.
   잠금 파일의 `sdks.Axiontela` 는 `axiontela.lock.json` 과 같아야 한다 — 다르면 구성이 멈춘다. 잠금 파일에는 Windows x64 패키지만.
4. `Thesoryta::Registry` 는 GenesyraCore 의 **PRIVATE** 의존이다 — sbx::asset 헤더는 그대로이고 `<thesoryta/…>` 는 core/asset 만 include
   한다 (tools/check_includes.py — 자체 시험 38 → 39). 패키지는 Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release lib 로.

## 결과

- 에셋 DB 의 공개 API · 문제 코드 · `.meta` 바이트 · 프로젝트 검사 결과는 바뀌지 않는다 (`tests/unit/project/test_asset_database.cpp` ·
  `test_asset_groups.cpp` · 에셋 브라우저 · 패키지 시험 그대로 통과). 에셋 DB 는 시뮬레이션 밖이라 WorldHash · 리플레이와 무관하다.
- 달라진 점: A5 의 글 (링크 · 이식할 수 없는 경로 · 크기) 은 Thesoryta 의 이유를 덧붙인다. 이식성 규칙이 넓어져 (Windows 예약 이름 ·
  끝의 점/공백 · 잘못된 UTF-8) 예전에 지나던 이름도 A5 가 될 수 있다 — 어차피 Windows 에서 쓸 수 없는 이름이다. `<원본>.tmeta` (Thesoryta
  사이드카) 가 있으면 그것을 먼저 읽는다 — Genesyra 프로젝트에는 없다.
- 새 구성은 처음 한 번 Thesoryta 패키지를 받는다 (Windows 약 16 MB — Debug · Release lib). 오프라인이면 캐시에 같은 아카이브를 두거나 SYSTEM.
- **render/asset** (스프라이트 아틀라스 · PNG 디코드 · GPU 업로드 · 경로 FNV id) 와 **.sbpkg** (`core/package/GamePackage`) 는 이 ADR 의
  범위가 아니다 — Thesoryta v0.1 에 이미지 디코더 · GPU 업로드가 없고, .sbpkg → .tpack 은 패키지 형식 변경 (09) 이라 따로 결정한다 [계획].
- **Linux · macOS**: Thesoryta 는 아직 Windows x64 패키지만 낸다 — 그 플랫폼은 `-D SBX_THESORYTA_MODE=SOURCE`.
- 대안: (가) 선택 옵션으로 두 구현을 같이 — 두 구현을 같이 고쳐야 해 하지 않았다 (0292 ~ 0294 와 같은 판단). (나) Thesoryta 의 `.tmeta`
  로 사이드카를 바꾸기 — 프로젝트 파일 형식이 바뀌어 하지 않았다.
- 재검토: render/asset 의 파일 읽기 · 핫 리로드를 Thesoryta VFS · FileWatcher 로, .sbpkg 를 .tpack 으로 옮길 때 새 ADR.
