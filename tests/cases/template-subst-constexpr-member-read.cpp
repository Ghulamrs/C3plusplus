// cx-m87aa: a class template's constexpr member reading its own object's members - `k`, `this->k` - asked for a constant ahead
// of its batch (an array bound, a static_assert, a case label): the typed fold reads the leaf the call's `this` points at.
// Measured against clang -std=c++11 -pedantic-errors.
extern "C" int printf(const char *, ...);
template <class T> struct W {
    T v; int k;
    constexpr W(T a, int b) : v(a), k(b) {}
    constexpr int kept() const { return k; }
    constexpr int both() const { return this->k * 2 + k; }
    constexpr T get() const { return v; }
    constexpr int over(int n) const { return n / k + v; }
    constexpr bool big() const { return k > 3 && v != 0; }
};
constexpr W<int> w(6, 3);
constexpr W<char> c('a', 4);
static_assert(w.kept() == 3 && w.both() == 9 && w.get() == 6 && c.kept() == 4, "W");
static_assert(w.over(12) == 10 && c.big() && !w.big(), "over");
int main() {
    constexpr W<short> s(2, 5);
    char a[w.kept()]; char b[c.both()]; char d[s.kept()];
    switch (4) { case c.kept(): printf("four\n"); break; default: printf("other\n"); }
    printf("%d %d %d %d %d\n", (int)sizeof a, (int)sizeof b, (int)sizeof d, w.get(), c.kept());
    printf("%d %d %d %d\n", w.over(9), (int)c.big(), s.both(), s.get());
    return 0;
}
