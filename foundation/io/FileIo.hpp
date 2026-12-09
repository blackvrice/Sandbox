#pragma once
// 파일 읽기·쓰기. docs/09-SERIALIZATION.md 3.4.
//
// 실패는 Expected 로 돌려준다 (예외를 밖으로 내지 않는다 — std::filesystem 의 error_code 오버로드만 쓴다).
// 시뮬레이션 코드가 직접 부르지 않는다: 세이브·로드·도구 경계에서만 쓴다.
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/io/FileIo.hpp>
#include "foundation/types/Error.hpp"
namespace sbx::io {
using axiontela::io::createDirectories;
using axiontela::io::displayPath;
using axiontela::io::readFile;
using axiontela::io::renameRetrying;
using axiontela::io::replaceDirectory;
using axiontela::io::writeFileAtomic;
} // namespace sbx::io
