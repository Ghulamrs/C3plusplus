extern "C" int printf(const char *, ...);
template <class T> struct W {
    T v; int k; bool on; unsigned char c; short z;
    constexpr W(T a, int b) : k(v + b), v(a), on(b != 0), c(200), z() {}
    constexpr W() : v(1), k{2}, on(false), c(3), z(5) {}
    constexpr int kept() const { return k; }
    constexpr int sum() const { return v + k + on + c + z; }
};
constexpr W<int> w(6, 3);
constexpr W<short> s;
constexpr W<char> q(2, 0);
static_assert(w.kept() == 9, "W");
static_assert(w.sum() == 6 + 9 + 1 + 200 + 0, "sum");
static_assert(s.sum() == 11, "s");
static_assert(!q.on && q.c == 200 && q.k == 2, "q");
int main() {
    char a[w.kept()];
    W<int> r(w.v, 1);
    printf("%d %d %d %d\n", (int)sizeof a, w.v, w.c, s.sum());
    printf("%d %d %d %d\n", r.sum(), q.sum(), q.kept(), (int)sizeof(W<char>));
    return 0;
}
