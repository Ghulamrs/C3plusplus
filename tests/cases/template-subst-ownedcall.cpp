// R5-e: a class local over the parameters built from a function template's call, chosen after the walk (castsAfter).
#include <stdio.h>

template <class T> struct Holder {
    T v;
    Holder(T x);
    ~Holder();
};
template <class T> Holder<T>::Holder(T x) : v(x) { printf("built %d\n", (int)x); }
template <class T> Holder<T>::~Holder() { printf("gone %d\n", (int)v); }

template <class T> struct Plain {
    T v;
    Plain(T x, T y);
};
template <class T> Plain<T>::Plain(T x, T y) : v(x * 10 + y) {}

template <class T> struct Moved {
    T v;
    Moved(T x);
    Moved(const Moved &o);
    Moved(Moved &&o);
};
template <class T> Moved<T>::Moved(T x) : v(x) {}
template <class T> Moved<T>::Moved(const Moved &o) : v(o.v + 100) {}
template <class T> Moved<T>::Moved(Moved &&o) : v(o.v + 1) { o.v = 0; }

template <class T> T &&mv(T &x) { return static_cast<T &&>(x); }
template <class T> T take(T a) {
    Moved<T> m(a);
    Moved<T> n(mv(m));
    return n.v * 10 + m.v;
}

template <class T> T twice(T v) { return v + v; }
template <class T> T less(T v, T by) { return v - by; }

template <class T> T keep(T a) {
    Holder<T> h(twice(a));
    return h.v + 1;
}
template <class T> T pair(T a, T b) {
    Plain<T> p(twice(a), less(b, a));
    return p.v;
}

int main() {
    printf("%d\n", keep(3));
    printf("%d\n", (int)keep(5L));
    printf("%d\n", pair(2, 9));
    printf("%d\n", (int)pair(1L, 4L));
    printf("%d\n", take(4));
    return 0;
}
