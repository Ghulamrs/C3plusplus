#include <cstdio>
#include <unordered_map>
int main() {
    std::unordered_map<int, int> m;
    m[1] = 2; m[3] = 4;
    std::unordered_map<int, int>::iterator i = m.find(1);
    m.erase(i);
    std::printf("%d\n", static_cast<int>(m.size()) + m[3]);
}
