#include <chrono>
#include <cstdio>
#include <map>

int main() {
    typedef std::chrono::time_point<std::chrono::steady_clock, std::chrono::milliseconds> point;
    point a(std::chrono::milliseconds(2500)), b(std::chrono::milliseconds(700)), c(std::chrono::milliseconds(2500));
    std::map<int, int> m;
    m[3] = 30, m[1] = 10, m[2] = 20;
    int sum = 0;
    for (std::map<int, int>::reverse_iterator i = m.rbegin(); i != m.rend(); ++i) sum = sum * 10 + i->first;
    std::printf("%d %d %d %d\n", (int)(a == c), (int)(a == b), (int)(a != b), sum);
    return 0;
}
