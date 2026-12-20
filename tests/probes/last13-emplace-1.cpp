#include <cstdio>
#include <vector>
static int ctor, copy, move_, dtor;
struct Five { int get() const { return 5; } };
struct Meter {
    int v_;
    template <class T> explicit Meter(T &&t) : v_(t.get()) { ctor++; }
    Meter(const Meter &o) : v_(o.v_) { copy++; }
    Meter(Meter &&o) : v_(o.v_) { move_++; }
    ~Meter() { dtor++; }
};
struct Two { int a, b; Two(int x, int y) : a(x), b(y) {} template <class T> Two(const T &t, int y) : a(t.get()), b(y) {} };
int main() {
    {
        std::vector<Meter> all; all.reserve(4);
        Five five; const Five cf = Five();
        all.emplace_back(five); all.emplace_back(Five()); all.emplace_back(cf);
        std::vector<Two> two; two.reserve(4);
        two.emplace_back(1, 2); two.emplace_back(five, 3);
        int sum = 0; for (std::size_t i = 0; i < all.size(); i++) sum += all[i].v_;
        std::printf("%d %d %d %d\n", (int)all.size(), sum, two[0].a + two[0].b, two[1].a + two[1].b);
    }
    std::printf("c%d cp%d mv%d d%d\n", ctor, copy, move_, dtor);
    return 0;
}
