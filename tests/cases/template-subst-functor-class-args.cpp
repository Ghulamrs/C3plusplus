#include <cstdio>
#include <functional>
#include <string>
#include <utility>

struct Id { int v; };
struct Pt { int x, y; long z; };

struct Sink {
    int total = 0;
    int take(Id i) { total += i.v; return total; }
    long both(Pt p, Id i) const { return p.x + p.y + p.z + i.v; }
};

template <class S, class T> int feed(S &s, T t) { return s.take(t); }
template <class S, class P, class T> long pair2(const S &s, P p, T t) { return s.both(p, t); }
template <class F, class... A> long relay(const F &f, A &&... a) { return f(std::forward<A>(a)...); }

int main() {
    int base = 1;
    std::function<int(Id)> a = [&](Id i) { return i.v + base; };
    std::function<int(Id, const std::string &)> b = [&](Id i, const std::string &s) { return i.v + (int)s.size(); };
    std::function<long(Pt, Id)> c = [](Pt p, Id i) { return p.x + p.y + p.z + i.v; };
    std::function<void(Id, int &)> d = [](Id i, int &out) { out += i.v; };
    std::string s("abcd");
    Id i = {5};
    Pt p = {1, 2, 3};
    Sink k;
    int out = 2;
    d(i, out);
    int f1 = feed(k, i);
    int f2 = feed(k, i);
    std::printf("%d %d %ld %d %d %ld %ld %d\n", a(i), b(i, s), c(p, i), f1, f2, pair2(k, p, i),
                relay([](Pt q, Id j) { return q.z * j.v; }, p, i), out);
    return 0;
}
