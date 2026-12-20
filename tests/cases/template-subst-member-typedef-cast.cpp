#include <cstdio>
#include <map>
int main() {
    std::map<int, int> m;
    m[1] = 4; m[3] = 9;
    std::map<int, int>::reverse_iterator r = m.rbegin();
    std::printf("%d\n", r->second + m.rbegin()->first);
}
