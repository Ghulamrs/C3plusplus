// Member templates made from the read where another of the name has the same arguments (`take(T)`, `take(T *)` at T = int),
// where the signature names a class not made yet, and under a bare `noexcept`: each prints which was chosen and its layers.
#include <cstdio>
template <class T> struct Wide { T a, b; };
template <int N> struct Row { int v[N]; };
struct Plain {
    int n;
    template <class T> int take(T) const { return n + 100 + (int)sizeof(T); }
    template <class T> int take(T *) const { return n + 200 + (int)sizeof(T); }
    template <class T> int ref(T &t) { return t + 300; }
    template <class T> int ref(const T &t) { return t + 400; }
    template <class T> static int put(int, T) { return 500 + (int)sizeof(T); }
    template <class T> static int put(int, T *) { return 600 + (int)sizeof(T); }
    template <class T> int side(T t) { return n + t; }
    template <class T> int side(T t) const { return n - t; }
    template <class T> int wide(const Wide<T> *w) const { return (int)sizeof(*w) + n; }
    template <int K> int row(const Row<K> *r) noexcept { return (int)sizeof(*r) + K; }
    template <class T> int down(T t) { return t > 0 ? down(t - 1) + 2 : 700; }
    template <class T> int down(T *t) { return down(*t) + 1; }
};
template <class U, int N> struct Layer {
    int kind;
    template <class T> Layer(T) : kind(1000 + (int)sizeof(T) * 10 + (int)sizeof(U)) {}
    template <class T> Layer(T *) : kind(2000 + (int)sizeof(T) * 10 + (int)sizeof(U)) {}
    template <class T> int both(T) const { return N * 100 + (int)sizeof(T) * 10 + (int)sizeof(U); }
    template <class T> int both(T *) const { return N * 1000 + (int)sizeof(T) * 10 + (int)sizeof(U); }
    template <int K> int span(const Row<N + K> *r, const Row<K> *) const { return (int)sizeof(*r) + K; }
    template <int K> int values(const Row<N + K> *, const Row<K> *) const { return N * 100 + K; }
};
int main() {
    Plain p = { 1 };
    const Plain c = { 50 };
    int i = 7;
    const int k = 8;
    short s = 3;
    Wide<char> w = { 'a', 'b' };
    Row<3> r3 = { { 1, 2, 3 } };
    Row<5> r5 = { { 1, 2, 3, 4, 5 } };
    std::printf("take %d %d %d %d\n", p.take(i), p.take(&i), p.take(s), c.take(&s));
    std::printf("ref %d %d\n", p.ref(i), p.ref(k));
    std::printf("put %d %d %d\n", Plain::put(1, i), Plain::put(1, &i), Plain::put(1, &s));
    std::printf("side %d %d\n", p.side(5), c.side(5));
    std::printf("wide %d row %d %d\n", p.wide(&w), p.row(&r3), p.row(&r5));
    std::printf("down %d %d\n", p.down(3), p.down(&i));
    Layer<short, 2> a(i), b(&i);
    Layer<char, 4> d(s), e(&s);
    std::printf("layer %d %d %d %d\n", a.kind, b.kind, d.kind, e.kind);
    std::printf("both %d %d %d %d\n", a.both(i), a.both(&i), d.both(s), d.both(&s));
    std::printf("span %d %d\n", a.span<3>(&r5, &r3), a.values<3>(&r5, &r3));
}
