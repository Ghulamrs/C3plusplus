#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

int main() {
    std::vector<std::string> parts;
    parts.push_back("a");
    parts.push_back("_GLOBAL__N_1");
    const bool in = std::find(parts.begin(), parts.end(), "_GLOBAL__N_1") != parts.end();
    const bool out = std::find(parts.begin(), parts.end(), "zz") != parts.end();
    std::printf("%d %d\n", in ? 1 : 0, out ? 1 : 0);
    return 0;
}
