// std::binary_search over a sorted vector and a sorted array.
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

int main() {
    const int a[] = { 1, 3, 5, 7 };
    std::vector<std::string> names;
    names.push_back("alpha");
    names.push_back("beta");
    names.push_back("gamma");
    std::printf("%d %d %d %d %d %d\n", std::binary_search(a, a + 4, 5), std::binary_search(a, a + 4, 4),
                std::binary_search(a, a + 4, 8), std::binary_search(names.begin(), names.end(), std::string("beta")),
                std::binary_search(names.begin(), names.end(), std::string("delta")),
                std::binary_search(a, a, 1));
    return 0;
}
