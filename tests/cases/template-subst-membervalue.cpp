// Member bodies of class templates over int non-type parameters, made from the read under -templates=subst: the value
// read in arithmetic, a comparison, a const local and a loop bound, two bindings of each class.
extern "C" int printf(const char *, ...);

template <class T, int N> struct Ring {
    T v[4];
    int at;
    int step() { at = (at + N) % 4; return at; }
    T scaled(T x) const { return x * N + 1; }
    bool wide() const { return N > 2; }
};

template <int A, int B> struct Span {
    int lo;
    int width() const { const int w = B - A; return w * 2 + lo; }
    int sum() const { int s = 0; for (int i = A; i < B; ++i) s += i; return s; }
};

int main() {
    Ring<int, 3> r;
    r.at = 0;
    Ring<long long, 5> q;
    q.at = 1;
    int a = r.step();
    int b = r.step();
    printf("%d %d %d %d\n", a, b, r.scaled(4), r.wide() ? 1 : 0);
    printf("%d %lld %d\n", q.step(), q.scaled(2), q.wide() ? 1 : 0);
    Span<1, 5> s;
    s.lo = 7;
    Span<-2, 3> t;
    t.lo = 0;
    printf("%d %d %d %d\n", s.width(), s.sum(), t.width(), t.sum());
    return 0;
}
