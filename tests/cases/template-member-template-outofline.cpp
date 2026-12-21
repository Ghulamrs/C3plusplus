// A class template's member templates defined outside it: types, values, a static one, two own names (cx-m86s).
#include <stdio.h>

template <class T> struct Box {
    T v;
    template <class U> U as() const;
    template <class U> T plus(U u) const;
    template <int K> T times() const;
    template <class U, class W> static int both(U u, W w);
};
template <class T> template <class U> U Box<T>::as() const { return static_cast<U>(v); }
template <class T> template <class V> T Box<T>::plus(V u) const { return static_cast<T>(v + u); }
template <class T> template <int K> T Box<T>::times() const { return v * K; }
template <class T> template <class U, class W> int Box<T>::both(U u, W w) { return static_cast<int>(sizeof(T) + u + w); }

template <int N> struct Grid {
    template <int K> int f() const;
};
template <int N> template <int K> int Grid<N>::f() const { return N * 10 + K; }

int main() {
    Box<int> b;
    b.v = 7;
    Box<double> d;
    d.v = 2.5;
    printf("%d %d %d\n", b.as<int>(), b.plus(3), b.times<4>());
    printf("%d %.2f %.2f\n", d.as<int>(), d.plus(1), d.times<3>());
    printf("%d %d\n", Box<char>::both(1, 2), Box<int>::both(3, 4L));
    Grid<3> g;
    Grid<5> h;
    printf("%d %d %d\n", g.f<1>(), g.f<2>(), h.f<7>());
    return 0;
}
