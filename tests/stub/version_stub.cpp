// 시험용 가짜 프로그램 (APP-F-02, ADR-0265 — CTest version_compat). 다른 이름 (GenesyraServer 등) 으로 복사해 섞인 설치를 흉내 낸다:
//   --version-json  옆의 <이름>.json 을 그대로 낸다 (없으면 옛 빌드처럼 종료 코드 2 — 그 옵션을 모른다)
//   --version       "<이름> 0.0.1 (stub)"
// 엔진을 링크하지 않는다 (표준 라이브러리만).
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

int main(int argc, char** argv) {
    if (argc < 2) {
        return 2;
    }
    const std::filesystem::path self(argv[0]);
    const std::string stem = self.stem().string();
    const std::string_view arg = argv[1];
    if (arg == "--version") {
        std::printf("%s 0.0.1 (stub)\n", stem.c_str());
        return 0;
    }
    if (arg == "--version-json") {
        std::ifstream in(self.parent_path() / (stem + ".json"), std::ios::binary);
        if (!in) {
            std::fprintf(stderr, "알 수 없는 옵션: --version-json\n");
            return 2;
        }
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::fwrite(text.data(), 1, text.size(), stdout);
        return 0;
    }
    return 2;
}
