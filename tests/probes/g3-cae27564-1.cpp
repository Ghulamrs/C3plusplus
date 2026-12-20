#include <cstdio>
#include <deque>
enum Color { Red = 3, Blue = 9 };
int main() {
    std::deque<double> d; std::deque<char> c; std::deque<long long> l; std::deque<const char *> p; std::deque<Color> e; std::deque<bool> b;
    for (int i = 0; i < 40; i++) { d.push_back(i * 0.5); c.push_front((char)('a' + i % 26)); l.push_back(1LL << i); b.push_back(i % 3 == 0); }
    p.push_back("xy"); p.push_front("zw"); e.push_back(Red); e.push_front(Blue);
    d[7] *= 3; c[39] = 'Z'; l[35] -= 5; e[0] = Red; b[1] = true;
    const std::deque<double> &cd = d; const std::deque<long long> &cl = l;
    std::printf("%g %g %c %c %lld %lld %s%s %d %d %d %d\n", cd[7], cd[39], c[0], c[39], cl[35], cl[2], p[0], p[1], (int)e[0], (int)e[1], (int)b[1], (int)b[2]);
    return 0;
}
