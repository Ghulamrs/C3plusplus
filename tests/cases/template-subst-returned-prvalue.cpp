#include <cstdio>
#include <unordered_map>
int main() {
    std::unordered_map<int, int> m;
    m.insert(std::pair<const int, int>(3, 4));
    std::pair<std::unordered_map<int, int>::iterator, bool> r = m.insert(std::pair<const int, int>(5, 6));
    std::printf("%d\n", static_cast<int>(m.size()) + r.first->second + (r.second ? 10 : 0));
}
