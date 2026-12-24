extern "C" int printf(const char *, ...);
template <class T> struct W {
    T v; double h; int k;
    constexpr W(T a, int b) : v(a), h(a / 2 + 0.25), k(b) {}
    constexpr T get() const { return v; }
    constexpr double half() const { return h; }
    constexpr double mix(double x) const { return (v + k) * x - h; }
    constexpr float low() const { return k > 2 ? 0.5f : 1.5f; }
    constexpr int kept() const { return k; }
};
constexpr W<double> d(3.0, 4);
constexpr W<int> i(7, 1);
constexpr W<float> f(0.5f, 9);
constexpr double dh = d.half(), dm = d.mix(2.0), ih = i.half(), im = i.mix(0.5);
constexpr float fl = f.low(), fg = f.get();
static_assert(d.get() == 3.0 && dh == 1.75 && dm == 12.25, "d");
static_assert(i.get() == 7 && ih == 3.25 && im == 0.75, "i");
static_assert(fl == 0.5f && fg == 0.5f && i.low() == 1.5f, "f");
int main() {
    char a[d.kept() + (d.half() > 1.5 ? 1 : 0)];
    W<double> r(d.get(), 2);
    printf("%d %g %g %g %g\n", (int)sizeof a, d.get(), dh, dm, r.mix(1.0));
    printf("%d %g %g %g %g %g\n", i.get(), ih, im, (double)fl, (double)fg, f.half());
    return 0;
}
