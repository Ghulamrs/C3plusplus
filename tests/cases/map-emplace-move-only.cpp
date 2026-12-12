// [associative.reqmts] a_uniq.emplace(k, v): the element is built from its arguments, so a move-only mapped value is moved
// into it, and [map.access]/1 operator[] value-initialises the mapped value in place, with no copy made before it.
#include <cstdio>
#include <map>
#include <utility>
struct Only {
    int v;
    explicit Only(int x) : v(x) {}
    Only(Only &&o) : v(o.v) { o.v = 0; }
    Only(const Only &) = delete;
};
struct Loud {
    int v;
    Loud() : v(7) { std::printf("make "); }
    Loud(const Loud &o) : v(o.v) { std::printf("copy "); }
    ~Loud() { std::printf("~%d ", v); }
};
int main() {
    std::map<int, Only> m;
    std::pair<std::map<int, Only>::iterator, bool> a = m.emplace(1, Only(10));
    Only two(20);
    std::pair<std::map<int, Only>::iterator, bool> b = m.emplace(2, std::move(two));
    std::pair<std::map<int, Only>::iterator, bool> c = m.emplace(1, Only(30));
    std::printf("%d %d %d | %d %d %d | %d %d\n", a.second, b.second, c.second, a.first->second.v, b.first->second.v,
                c.first->second.v, two.v, static_cast<int>(m.size()));
    {
        std::map<int, Loud> l;
        l[3].v = 4;
        l[3].v++;
        std::printf("| %d\n", l[3].v);
    }
    std::printf("\n");
    return 0;
}
