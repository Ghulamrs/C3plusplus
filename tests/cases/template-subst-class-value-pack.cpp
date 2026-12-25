// cx-m87ap: a member body that expands its class's value pack is made from the class's read at the pack's length, a value a member.
extern "C" int printf(const char *, ...);
int add(int a, int b) { return a + b; }
int add(int a, int b, int c) { return a + b * c; }
template <int... Ns> struct Held {
    int m;
    Held() : m(add((Ns + 1)...)) {}
    int get() const { return add((!Ns)...); }
    int list() const { int a[] = { Ns..., -1 }; return a[0] * 10 + a[sizeof...(Ns)] + static_cast<int>(sizeof a / sizeof a[0]) * 100; }
    static int plain() { return static_cast<int>(sizeof...(Ns)); }
};
template <class T, unsigned char... Cs> struct Mixed {
    T sum() const { T a[] = { static_cast<T>(Cs)... }; T s = T(); for (unsigned i = 0; i < sizeof...(Cs); i++) s += a[i]; return s; }
};
int main() {
    Held<5, 0> h; Held<2, 3, 4> i;
    printf("%d %d %d %d\n", h.m, h.get(), h.list(), Held<5, 0>::plain());
    printf("%d %d %d %d\n", i.m, i.get(), i.list(), Held<2, 3, 4>::plain());
    Mixed<int, 200, 100> x; Mixed<double, 1, 2, 3> y;
    printf("%d %d\n", x.sum(), static_cast<int>(y.sum()));
    return 0;
}
