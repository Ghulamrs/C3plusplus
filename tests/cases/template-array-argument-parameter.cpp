// cx-m87cd: a parameter `T a` with T an array or a function is a pointer ([dcl.fct]/5), and T is still the array or the function in
// the body: its size, a local of it, the T of a class, of a member template and of a pack.
extern "C" int printf(const char *, ...);

template <class T> int first(T a) { return a[0]; }
template <class T> int counted(T a) {
    T own = { 4, 5, 6 };
    int sum = 0;
    for (unsigned i = 0; i < sizeof(T) / sizeof(own[0]); i++) sum += own[i] * a[i];
    return sum + (sizeof(a) == sizeof(int *) ? 1000 : 0);
}
template <class T> void bump(T a) { a[1]++; ++a; a[1]++; }
template <class T> int constant(const T a) { return a[2]; }
template <class T> int whole(T &a) { return static_cast<int>(sizeof(a) / sizeof(a[0])); }
template <class T> int through(T *a) { return (*a)[1]; }
template <class T> int middle(int before, T a, int after) { return before * 100 + a[1] * 10 + after; }
template <class T> int unnamed(T, int after) { return after; }

int twice(int v) { return v * 2; }
template <class F> int called(F f, int v) { return f(v) + (*f)(v); }
template <class F> int kept(F f) { F *own = f; return own(5); }
template <class T> int handed(int (*f)(T), T a) { return f(a); }
int second(int *a) { return a[1]; }

template <class T, class U> int packed2(T a, U b) { return a[2] + b; }
template <class... Ts> int packed(Ts... all) { return packed2(all...); }

template <class T> struct Row {
    T held;
    int steady(const T a) const { return a[2] + held[2]; }
    int take(T a) const { return a[0] + held[0]; }
    static int size(T a, int more) { return static_cast<int>(sizeof(T) / sizeof(a[0])) + more; }
    template <class U> int both(T a, U b) const { return a[1] + b[1] + held[1]; }
    virtual int last(T a) { return a[2]; }
};
template <class T> struct Longer : Row<T> {
    int last(T a) { return a[2] * 2; }
};
struct Plain {
    template <class T> int of(T a) const { return a[1] + static_cast<int>(sizeof(T) / sizeof(a[0])); }
    template <class T> static int fixed(const T a) { return a[2]; }
};
template <class F> struct Holder {
    F *f;
    Holder(F g) : f(g) {}
    int run(int v) const { return f(v); }
};
template <class T> int inner(T a) {
    int (*pick)(T) = second;
    return pick(a) + a[0];
}

int main() {
    int a[3] = { 7, 8, 9 };
    printf("%d %d %d\n", first<int[3]>(a), first<const int[3]>(a), first(a));
    printf("%d\n", counted<int[3]>(a));
    bump<int[3]>(a);
    printf("%d %d %d\n", a[0], a[1], a[2]);
    printf("%d %d %d\n", constant<int[3]>(a), whole<int[3]>(a), through<int[3]>(&a));
    printf("%d %d\n", middle<int[3]>(1, a, 2), unnamed<int[3]>(a, 6));
    printf("%d %d %d\n", called<int(int)>(twice, 3), called(twice, 4), kept<int(int)>(twice));
    printf("%d %d\n", handed<int[3]>(second, a), packed<int[3], int>(a, 1));
    Row<int[3]> r;
    r.held[0] = 1, r.held[1] = 2, r.held[2] = 3;
    printf("%d %d %d %d\n", r.take(a), Row<int[3]>::size(a, 1), r.both(a, a), r.both<int[3]>(a, a));
    Longer<int[3]> l;
    Row<int[3]> *p = &l;
    printf("%d %d\n", p->last(a), r.last(a));
    Plain q;
    printf("%d %d\n", q.of<int[3]>(a), Plain::fixed<int[3]>(a));
    Holder<int(int)> h(twice);
    printf("%d %d\n", h.run(21), inner<int[3]>(a));
    printf("%d %d\n", r.steady(a), constant<const int[3]>(a));
    return 0;
}
