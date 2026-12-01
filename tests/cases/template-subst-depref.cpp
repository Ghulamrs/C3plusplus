// R5-c step 13: a dependent-name member call over a call's result as the callee declares it - `T &` an lvalue, a
// const scalar a prvalue of its type, a const class a temporary - and a member returning void as a statement.
#include <stdio.h>

int store = 5;
int &cell() { return store; }
const int &ccell() { return store; }
const int cval() { return 7; }

struct Pt { int x; };
const Pt cpt() { Pt p = { 11 }; return p; }

template <typename T>
struct Acc {
    T v;
    int n;
    Acc(T x);
    T &ref() { return v; }
    int put(T t, int &r) { r += static_cast<int>(t); return r; }
    int seen(T t, const int &r) const { return static_cast<int>(t) + r; }
    int plus(T t, int x) { return static_cast<int>(t) * x; }
    int over(T t, const Pt &p) { return static_cast<int>(t) + p.x; }
    int same(T t, T &w) { w = w + t; return static_cast<int>(w); }
    void touch(T t) { n += static_cast<int>(t); }
    int run(T t) {
        touch(t);
        int a = put(t, cell());
        int b = seen(t, ccell());
        int c = plus(t, cval());
        int d = over(t, cpt());
        int e = same(t, ref());
        return a + b + c + d + e + n;
    }
    int look(T t) const { return seen(t, ccell()); }
};

template <typename T>
Acc<T>::Acc(T x) : v(x), n(0) {}

int main() {
    Acc<int> a(2);
    Acc<short> s(3);
    const int r = a.run(1);
    printf("%d %d\n", r, store);
    const int q = s.run(2);
    const int w = s.look(4);
    printf("%d %d %d\n", q, w, store);
    return 0;
}
