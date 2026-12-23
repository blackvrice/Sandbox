// GenesyraScript 서식 맞추기 (IDE-P7-03, ADR-0234) — 배치를 지키는 포매터. 규칙 · 거절 · 샘플 (이미 맞춘 글은 그대로) · 망가뜨린 샘플을 다시
// 맞추면 처음 글, 맞춘 팩의 컴파일 결과 (소스 자리 빼고) 가 처음과 같다.

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <semantoryta/sbs/lang/Codegen.hpp>
#include "script/tools/Formatter.hpp"
#include <semantoryta/sbs/vm/Bytecode.hpp>
#include "script/GenesyraScript.hpp"

using namespace sbx;
using namespace sbx::script;
namespace fs = std::filesystem;

namespace {

std::string fmt(std::string_view src) {
    auto r = formatSource(src, "t.ts");
    REQUIRE_MESSAGE(r.has_value(), (r ? std::string() : r.error().describe()));
    return *r;
}

std::string readFile(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// 샘플 팩 — 팩 폴더 (scripts/ 를 가진) 마다 파일들 ("scripts/a.ts")
std::map<fs::path, std::vector<SourceFile>> samplePacks() {
    std::map<fs::path, std::vector<SourceFile>> packs;
    for (const auto& e : fs::recursive_directory_iterator(SBX_SAMPLES_DIR)) {
        if (!e.is_regular_file() || e.path().extension() != ".ts" || e.path().filename().string().ends_with(".d.ts")) {
            continue;
        }
        if (e.path().parent_path().filename() != "scripts") {
            continue;
        }
        const fs::path pack = e.path().parent_path().parent_path();
        packs[pack].push_back({"scripts/" + e.path().filename().string(), readFile(e.path())});
    }
    return packs;
}

// 소스 자리 (줄 · 열) 를 뺀 모듈 바이트
std::vector<u8> withoutPositions(bc::Module m) {
    for (bc::Function& f : m.functions) {
        for (bc::LineEntry& l : f.lines) {
            l.line = 0;
            l.column = 0;
        }
        f.line = 0;
        f.column = 0;
    }
    return bc::serialize(m);
}

// 줄 처음 빈칸을 지우고 낱말 사이 빈칸을 늘린 글 (줄바꿈 · 낱말은 그대로)
std::string mangle(std::string_view src) {
    std::string out;
    bool lineStart = true;
    bool inString = false; // 대충 — 따옴표 · 템플릿 · 주석 안은 건드리지 않는다
    char quote = 0;
    bool comment = false;
    for (usize i = 0; i < src.size(); ++i) {
        const char c = src[i];
        if (c == '\n') {
            comment = false;
            lineStart = true;
            if (quote != '`') {
                inString = false;
            }
            out += c;
            continue;
        }
        if (lineStart && (c == ' ' || c == '\t') && !inString) {
            continue;
        }
        lineStart = false;
        if (!inString && !comment && c == '/' && i + 1 < src.size() && (src[i + 1] == '/' || src[i + 1] == '*')) {
            comment = src[i + 1] == '/';
            if (src[i + 1] == '*') { // 블록 주석은 통째로
                const usize e = src.find("*/", i);
                out.append(src.substr(i, e + 2 - i));
                i = e + 1;
                continue;
            }
        }
        if (!comment) {
            if (inString && c == quote && src[i - 1] != '\\') {
                inString = false;
            } else if (!inString && (c == '"' || c == '\'' || c == '`')) {
                inString = true;
                quote = c;
            }
        }
        out += c;
        if (!inString && !comment && c == ' ') {
            out += "  "; // 빈칸 하나를 셋으로
        }
    }
    return out;
}

} // namespace

TEST_SUITE("script") {
    TEST_CASE("formatter (ADR-0234): 들여쓰기 · 줄 안 빈칸 · 빈 줄 · 끝 줄바꿈 — 줄바꿈 자리 · 낱말 · 주석은 그대로") {
        CHECK(fmt("function f(a:i32,b :i32):i32{\nreturn a+b*2\n}") == "function f(a: i32, b: i32): i32 {\n  return a + b * 2\n}\n");
        CHECK(fmt("const x=[1,-2,  3 ]\n\n\n\nlet y = - x[0]  \n") == "const x = [1, -2, 3]\n\nlet y = -x[0]\n");
        CHECK(fmt("\n\nif(a&&!b){f( x ,y )}else{ g() }") == "if (a && !b) { f(x, y) } else { g() }\n");
        CHECK(fmt("i++\n--j\nx = i++ + 1") == "i++\n--j\nx = i++ + 1\n");
        CHECK(fmt("const o = {a:1,b:{}}\nconst p = {\n   a: 1, // 하나\n       b: 2\n}") ==
              "const o = { a: 1, b: {} }\nconst p = {\n  a: 1, // 하나\n  b: 2\n}\n");
        // 한 줄에서 연 괄호들은 한 칸, 닫는 줄은 연 줄의 칸
        CHECK(fmt("foo({\na: 1\n})\nbar(1,\n2)") == "foo({\n  a: 1\n})\nbar(1,\n  2)\n");
        // 이어지는 줄 — . 으로 시작 · 앞 줄이 연산자로 끝남 · 삼항
        CHECK(fmt("const v = a\n.b()\nconst w = 1 +\n2\nconst t = c\n? 1\n: 2") ==
              "const v = a\n  .b()\nconst w = 1 +\n  2\nconst t = c\n  ? 1\n  : 2\n");
        // 삼항 · 선택 표시 · 타입 콜론
        CHECK(fmt("function g(a?:i32,b?:string){return a?1:2}") == "function g(a?: i32, b?: string) { return a ? 1 : 2 }\n");
        // switch — case 아래 한 칸, case 1: { } 는 case 칸
        CHECK(fmt("switch(k){\ncase 1:\nf()\nbreak\ncase 2: {\ng()\n}\ndefault:\nh()\n}") ==
              "switch (k) {\n  case 1:\n    f()\n    break\n  case 2: {\n    g()\n  }\n  default:\n    h()\n}\n");
        // 템플릿 끼움 · 여러 줄 템플릿 · 블록 주석 안은 그대로
        CHECK(fmt("const s = `a ${ x+1 } b`\nconst m = `\n   keep\n`\n/* a\n     b */") ==
              "const s = `a ${x + 1} b`\nconst m = `\n   keep\n`\n/* a\n     b */\n");
        // 제네릭 · 비교의 < > 는 원래 빈칸을 지킨다, 부르기 · 고르기는 붙인다
        CHECK(fmt("const m: Map<string, i32> = new Map<string, i32>()\nif (a<b) {}\nif (a < b) {}") ==
              "const m: Map<string, i32> = new Map<string, i32>()\nif (a<b) {}\nif (a < b) {}\n");
        // 화살표 · 펼침 · 선택 고르기
        CHECK(fmt("const f=(a:i32)=>a*2\nconst g = [...xs]\nconst h = o?.p?.q") == "const f = (a: i32) => a * 2\nconst g = [...xs]\nconst h = o?.p?.q\n");
        // 줄 끝 주석 앞 한 칸 · 주석 줄은 그 자리 들여쓰기
        CHECK(fmt("if (a) {\n// 안\nf()// 끝\n}") == "if (a) {\n  // 안\n  f() // 끝\n}\n");
        // 맞춘 글은 다시 맞춰도 그대로
        const std::string once = fmt("export default defineSystem({\nid:\"a\",\nonTick(ctx){\nif(ctx){return}\n}\n})");
        CHECK(once == "export default defineSystem({\n  id: \"a\",\n  onTick(ctx) {\n    if (ctx) { return }\n  }\n})\n");
        CHECK(fmt(once) == once);
        // CRLF 는 CRLF 로
        CHECK(fmt("if(a){\r\nf()\r\n}\r\n") == "if (a) {\r\n  f()\r\n}\r\n");
        CHECK(fmt("") == "");
        // 들여쓰기 칸 수
        CHECK(*formatSource("if (a) {\nf()\n}", "t.ts", FormatOptions{4}) == "if (a) {\n    f()\n}\n");
    }

    TEST_CASE("formatter (ADR-0234): 오류가 있으면 거절, 낱말열 견주기") {
        const auto bad = formatSource("function (", "t.ts");
        REQUIRE_FALSE(bad.has_value());
        CHECK(bad.error().message.starts_with("문법 오류가 있어 맞추지 않는다"));
        CHECK_FALSE(formatSource("const s = \"열린 문자열", "t.ts").has_value());
        CHECK(sameTokens("a+b", "a + b"));
        CHECK_FALSE(sameTokens("a - -b", "a--b"));
        CHECK_FALSE(sameTokens("return\nx", "return x")); // 줄바꿈 (ASI) 도 낱말의 일부
        CHECK_FALSE(sameTokens("a", "\"a"));
    }

    TEST_CASE("formatter (ADR-0234): 샘플 스크립트 — 맞춘 글은 그대로, 망가뜨려도 다시 맞추면 처음 글, 팩 컴파일 결과 (소스 자리 빼고) 같음") {
        usize files = 0;
        usize packsCompiled = 0;
        for (const auto& [pack, sources] : samplePacks()) {
            std::vector<SourceFile> formatted;
            for (const SourceFile& f : sources) {
                ++files;
                const auto once = formatSource(f.text, f.path);
                REQUIRE_MESSAGE(once.has_value(), (pack.string() + "/" + f.path + ": " + (once ? std::string() : once.error().describe())));
                // 첫 다른 줄을 보인다 (실패할 때 고칠 곳)
                std::string where;
                if (*once != f.text) {
                    std::istringstream a(f.text);
                    std::istringstream b(*once);
                    std::string la;
                    std::string lb;
                    for (usize n = 1; std::getline(a, la) && std::getline(b, lb); ++n) {
                        if (la != lb) {
                            where = std::to_string(n) + ": [" + la + "] → [" + lb + "]";
                            break;
                        }
                    }
                }
                CHECK_MESSAGE(*once == f.text, (pack.string() + "/" + f.path + " " + where));
                const auto again = formatSource(mangle(f.text), f.path);
                REQUIRE(again.has_value());
                CHECK_MESSAGE(*again == *once, (pack.string() + "/" + f.path + " (망가뜨린 글)"));
                formatted.push_back({f.path, *again});
            }
            DiagnosticList d1;
            DiagnosticList d2;
            const auto m1 = compileScripts(sources, d1);
            if (!m1) {
                continue; // 다른 팩을 가져오는 팩 (stash → @inventory) — 혼자 컴파일되지 않는다
            }
            const auto m2 = compileScripts(formatted, d2);
            REQUIRE_MESSAGE(m2.has_value(), d2.describeAll());
            CHECK_MESSAGE(withoutPositions(*m1) == withoutPositions(*m2), pack.string());
            ++packsCompiled;
        }
        CHECK(files >= 20);
        CHECK(packsCompiled >= 6);
        MESSAGE("서식 맞추기: 샘플 스크립트 " << files << " 개 · 컴파일 견준 팩 " << packsCompiled << " 개");
    }

    TEST_CASE("formatter (ADR-0234): 큰 파일 시간 (MESSAGE — 명령 한 번, 거절 검사 포함)") {
        std::string one;
        for (const auto& [pack, sources] : samplePacks()) {
            for (const SourceFile& f : sources) {
                one += f.text;
            }
        }
        std::string big;
        while (std::ranges::count(big, '\n') < 5000) {
            big += mangle(one);
        }
        const auto t0 = std::chrono::steady_clock::now();
        const auto r = formatSource(big, "big.ts");
        const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        REQUIRE(r.has_value());
        MESSAGE("서식 맞추기 " << std::ranges::count(big, '\n') << " 줄 · " << big.size() / 1024 << " KiB: " << ms << " ms (Debug)");
    }
}
