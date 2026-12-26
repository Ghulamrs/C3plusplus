// A lambda in a function template and in a member: called where it stands, by a name, through a pointer; its return type deduced over
// the parameters; the function's own constants read inside it, each with its value under the binding ([expr.prim.lambda]/4, /12).
extern "C" int printf(const char *, ...);

template <int N> struct Tag { enum { v = N * 2 }; static const int s = N + 1; static int g() { return N; } };
struct Pair { int a, b; };

template <class T> int called(T) { return [](int x) { return x + 1; }(1); }
template <class T> int sized() { return [] { return static_cast<int>(sizeof(T)); }(); }
template <class T> T twice(T t) { return [](T x) { return x + x; }(t); }
template <class T> T named(T t) { auto add = [](T x, T y) { return x + y; }; return add(t, add(t, 1)); }
template <class T> bool compared(T t) { auto less = [](const T &x, const T &y) { return x < y; }; return less(t, t + 1); }
template <class T> int constant(T) { const int k = sizeof(T); return [](int x) { return x + k; }(10); }
template <class T> int folded(T) { const int k = sizeof(T); return [](int x) { return x + Tag<k>::v + Tag<k>::s; }(1); }
template <class T> int chained(T) { const int k = sizeof(T); const int m = k * 2; auto l = [](int x) { return x + Tag<m + 1>::v + m; }; return l(1) + l(2); }
template <class T> int labelled(T) {
    const int k = sizeof(T);
    auto l = [](int x) { switch (x) { case k: return 1; case k + 1: return 2; default: return 3; } };
    return l(1) * 1000 + l(4) * 100 + l(5) * 10 + l(8);
}
template <class T> int counted(T) { enum { E = sizeof(T), F }; return [](int x) { return x * E + F; }(3); }
template <class T> int bounded(T) { enum { E = sizeof(T) }; return [](int x) { int a[E + 1] = { x }; return a[0] + static_cast<int>(sizeof a); }(7); }
template <class T> int narrow(T) { const unsigned char k = sizeof(T) * 40; return [](int x) { return x + k; }(4); }
template <class T> int pointed(T) { const int k = sizeof(T); int (*p)(int) = [](int x) { return x * k; }; return p(3); }
template <class T> int around(T) { static int n = sizeof(T); [](int by) { n += by; }(2); return n; }
template <class T> int nested(T) { const int k = sizeof(T); return [](int x) { return [](int y) { return y + k; }(x) * 2; }(5); }
template <class T> int captured(T t) { int n = 5; [&](T x) { n += static_cast<int>(x); }(t); return [n](int x) { return x + n; }(1); }
template <class T> int summed(const T *from, int n) {
    int all = 0;
    auto each = [&all](const T &x) { all += static_cast<int>(x); };
    for (int i = 0; i < n; i++) each(from[i]);
    return all;
}
template <int N> int valued() { return [](int x) { return x + N + Tag<N>::g(); }(1); }
template <class T> int pairs(T t) { return [](Pair p) { return p.a * 10 + p.b; }(Pair{ static_cast<int>(t), 2 }); }

template <class T> struct Box {
    enum { k = sizeof(T) };
    static const int size = sizeof(T) * 2;
    T held;
    int direct() const { return [] { return Box::k + 1; }(); }
    int mine() const { return [this](int x) { return static_cast<int>(held) + x; }(2); }
    int local() const { const int n = sizeof(T); return [](int x) { return x + n; }(1); }
    int listed() const { enum { E = sizeof(T), F }; return E * 10 + F; }
    int whole() const { const int n = size; auto l = [](int x) { return x + n; }; return l(100); }
    int counted() const { static int n = sizeof(T); return [](int x) { return x + n++; }(4) + n; }
};

#define THREE(f) printf(#f " %d %d %d\n", static_cast<int>(f('a')), static_cast<int>(f(1)), static_cast<int>(f(1.5)))
int main() {
    THREE(called); THREE(named); THREE(compared); THREE(constant); THREE(folded); THREE(chained); THREE(labelled); THREE(counted);
    THREE(bounded); THREE(narrow); THREE(pointed); THREE(around); THREE(nested); THREE(captured); THREE(pairs);
    printf("%d %d %d %.1f %d\n", sized<char>(), sized<short>(), sized<Pair>(), twice(1.25), twice(4));
    const double d[] = { 1.5, 2.5, 3 };
    const char c[] = { 1, 2, 3, 4 };
    printf("%d %d %d %d\n", summed(d, 3), summed(c, 4), valued<3>(), valued<40>());
    Box<char> x = { 3 };
    Box<int> y = { 40 };
    printf("%d %d %d %d %d\n", x.direct(), x.mine(), x.local(), x.whole(), x.counted());
    printf("%d %d %d %d %d\n", y.direct(), y.mine(), y.local(), y.whole(), y.counted());
    printf("%d %d\n", x.listed(), y.listed());
    return 0;
}
