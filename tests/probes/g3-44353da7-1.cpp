#include <cstdio>
#include <deque>
#include <string>
int dt = 0;
struct D { int v; D(int x) : v(x) {} D(const D &o) : v(o.v) {} ~D() { dt++; } };
enum E { A = 1, B = 2 };
int main() {
    std::deque<double> d; std::deque<const char *> p; std::deque<E> e; std::deque<long long> l; std::deque<D> o; std::deque<std::string> s;
    for (int i = 0; i < 9; i++) { d.push_back(i * 1.25); l.push_front(i * 1000000007LL); o.push_back(D(i)); s.push_back(std::string(i + 1, 'k')); }
    p.push_back("a"); p.push_back("b"); p.push_back("c"); e.push_back(A); e.push_back(B); e.push_front(B);
    int before = dt;
    d.pop_front(); d.pop_back(); p.pop_back(); e.pop_front(); l.pop_back(); l.pop_front(); o.pop_back(); o.pop_front(); o.pop_front(); s.pop_front(); s.pop_back();
    std::printf("%d %g %g %s %d %d %lld %lld %d %d %d %d %d\n", (int)d.size(), d.front(), d.back(), p.back(), (int)e.front(), (int)e.size(), l.front(), l.back(), (int)o.size(), o.front().v, dt - before, (int)s.front().size(), (int)s.back().size());
    return 0;
}
