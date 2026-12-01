// R5-m: pair's `second(static_cast<T2 &&>(b))` made from its read where T2 has a written `C(C &&)` beside a constructor
// template (vector's iterator pair): the replay, ranking, reads that template's declaration in a frame of its own and puts the
// outer one back, which the read never does - under -check=templates the frames must still be held equal.
#include <cstdio>
#include <map>
#include <type_traits>
#include <utility>
#include <vector>

struct C {
    int v;
    C();
    C(const C &o);
    C(C &&o);
    template <class It, class = typename std::enable_if<!std::is_integral<It>::value>::type>
    C(It a, It b) : v(static_cast<int>(b - a)) { printf("C range %d\n", v); }
    ~C();
};
C::C() : v(1) { printf("C()\n"); }
C::C(const C &o) : v(o.v + 100) { printf("C copy %d\n", v); }
C::C(C &&o) : v(o.v + 1000) { o.v = -1; printf("C move %d\n", v); }
C::~C() { printf("~C %d\n", v); }

int main() {
    std::map<int, std::vector<int> > m;
    m[3].push_back(7);
    m[3].push_back(8);
    m[5].push_back(1);
    printf("%d %d %d\n", static_cast<int>(m.size()), static_cast<int>(m[3].size()), m[5][0]);
    {
        std::pair<const int, C> p(4, C());
        printf("p %d %d\n", p.first, p.second.v);
        std::pair<int, C> q(6, C());
        printf("q %d %d\n", q.first, q.second.v);
    }
    return 0;
}
