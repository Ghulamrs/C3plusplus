#include <cstdio>
#include <map>
int main() {
    std::map<int, int> m;
    for (int i = 0; i < 6; i++) m[i] = i * 2;
    std::map<int, int>::iterator a = m.find(1), b = m.find(4);
    std::map<int, int>::iterator r = m.erase(a, b);
    std::printf("%d %d\n", static_cast<int>(m.size()), r->second);
}
