#include <map>
#include <cstdio>

struct Small { int a; };
struct Big { long long a, b, c; };

template <class T> struct Box {
    T v;
    T next(int k) const {
        T w = v;
        w.a += k;
        return w;
    }
    Box shifted(int k) const {
        Box b = *this;
        b.v.a -= k;
        if (k > 100) return *this;
        return b;
    }
};

int main() {
    Box<Small> s = {{1}};
    Box<Big> g = {{2, 3, 4}};
    std::map<int, int> m;
    m[1] = 10; m[2] = 20; m[3] = 30;
    std::map<int, int>::iterator at = m.erase(m.find(2));
    std::printf("%d %lld %lld %d %d %d %lld\n", s.next(5).a, g.next(6).a, g.next(0).c, s.shifted(1).v.a,
                at->first, static_cast<int>(m.size()), g.shifted(2).v.a);
}
