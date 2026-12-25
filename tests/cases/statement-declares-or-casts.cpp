// [stmt.ambig]/1, [dcl.ambig.res]/1: a statement that opens with `T(` is a declaration where the whole of it can be one, and
// an expression everywhere else: `T(k), s += 1;` builds a T and adds, `T(e), h(6);` declares two, `T(t)(int(k));` a function.
#include <cstdio>

static int sum = 0;
struct Mark {
    int v;
    Mark() : v(0) { sum++; }
    Mark(int k) : v(k) { sum += k; }
    Mark(int a, int b) : v(a * b) { sum += v; }
    int operator()(int more) const { return v + more; }
};
namespace shop {
    struct Item {
        int w;
        Item(int k) : w(k) { sum += 100 * k; }
    };
    template <int N> struct Pick {
        typedef Mark type;
        static int add(int k) { sum += N * k; return k; }
    };
}
template <int N> struct Sel {
    typedef Mark type;
    struct Deep { typedef shop::Item item; };
    static int start;
    static int add(int k) { sum += N + k; return k; }
};
template <int N> int Sel<N>::start = N;
static int twice(int k) { return 2 * k; }

static void show(const char *what) {
    std::printf("%s %d\n", what, sum);
    sum = 0;
}

static void expressions() {
    int k = 5, s = 0;
    Mark(k), s += 1;
    Mark(k), s++;
    shop::Item(k), s++;
    std::printf("s %d\n", s);
    show("lists");
    ::Mark(k + 0);
    ::twice(k);
    Mark{k};
    Mark(k)(3) + 1;
    Sel<1>::type(k + 1);
    Sel<1>::type{k};
    Sel<(1 > 2)>::add(k);
    shop::Pick<2>::add(k);
    shop::Pick<2>::type(k * 2);
    typename Sel<2>::type(k + 1);
    show("temporaries");
    unsigned(k + 1);
    int(k + 1);
    int(3.5);
    int{7};
    void(twice(k));
    Sel<3>::start = 4;
    Sel<3>::start * k;
    Sel<3>::type *none = 0;
    int(k), (s) += 4;
    std::printf("k %d s %d %d %d\n", k, s, Sel<3>::start, none == 0);
}

static void declarations() {
    int k = 5;
    Mark(a), h(6);
    Sel<1>::type(z)(5);
    { Sel<1>::type(k); k.v = 1; std::printf("inner %d\n", k.v); }
    shop::Pick<2>::type(y)(4);
    Sel<1>::Deep::item(d)(1);
    shop::Item(r)(4);
    decltype(k)(m);
    m = 2;
    int(*p) = &k, n(3);
    std::printf("%d %d %d %d %d %d %d %d %d\n", a.v, h.v, z.v, y.v, d.w, r.w, m, *p, n);
    show("declared");
}

// The parameter's parentheses may go, and then it is a function's: made() below.
static Mark (made)(int(k)) { return Mark(k + 1); }
static void functions() {
    int k = 5;
    { Mark(made)(int(k)); }
    Mark t(int(k + 0)), u(int(k), 2), w(Mark(3)), x(Sel<1>::type(4));
    std::printf("%d %d %d %d %d\n", made(1).v, t.v, u.v, w.v, x.v);
    sum = 0;
}

static void headers() {
    int k = 1, seen = 0;
    for (Mark(k + 1); k < 3; k++) seen++;
    for (Mark(q)(1); q.v < 3; q.v++) seen++;
    for (int(i) = 0, j = 4; i < j; i++) seen++;
    if (int(k)) seen++;
    if (int(q) = 3) seen += q;
    if (int(k + 1) == 4) seen++;
    int list[2] = { 10, 20 };
    for (int(v) : list) seen += v;
    while (Mark(k)(-5)) k++;
    std::printf("headers %d %d\n", k, seen);
    sum = 0;
}

template <class T>
int generic(T k) {
    int s = 0;
    T(k), s += 1;
    T(k + 1), s++;
    T{k};
    typename Sel<2>::type(k + 1);
    typename Sel<2>::type(w)(3);
    T(a) = k;
    T(b)(k), c(k);
    { T(k); k = 7; s += k; }
    T(*p) = &a;
    return s + *p + b + c + w.v;
}

int main() {
    expressions();
    declarations();
    functions();
    headers();
    std::printf("generic %d\n", generic(4));
    show("generic");
    return 0;
}
