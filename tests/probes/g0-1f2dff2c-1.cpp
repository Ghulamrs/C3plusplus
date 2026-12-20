#include <cstdio>
#include <new>
#include <cstdlib>
int copies = 0, templ = 0, dtors = 0;
struct X {
    int v;
    X(int x) : v(x) {}
    X(const X &o) : v(o.v) { copies++; }
    template <class U> X(U &o) : v(o.v + 100) { templ++; }
    template <class U> X(const U &o) : v(o.v + 1000) { templ++; }
    ~X() { dtors++; }
};
struct Y : X { Y(int x) : X(x) {} };
template <class T> struct Slots {
    T *items; int n;
    Slots() : items((T *)malloc(8 * sizeof(T))), n(0) {}
    void add(const T &v) { new (items + n) T(v); n++; }
    void addm(T &v) { new (items + n) T(v); n++; }
    void again(const T &v) { T keep(v); add(keep); }
    void againm(T &v) { T keep(v); addm(keep); }
    template <class D> void derived(const D &d) { T keep(d); new (items + n) T(d); n++; add(keep); }
    ~Slots() { while (n > 0) items[--n].~T(); free(items); }
};
int main() {
    {
        Slots<X> s;
        X x(1);
        const X cx(2);
        Y y(3);
        s.add(x); s.addm(x); s.again(cx); s.againm(x); s.derived(y); s.derived(cx);
        for (int i = 0; i < s.n; i++) printf("%d ", s.items[i].v);
        printf("\n%d %d\n", copies, templ);
    }
    printf("%d\n", dtors);
    return 0;
}
