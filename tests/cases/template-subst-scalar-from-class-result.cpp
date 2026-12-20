// `T t = wrap(u);` under a binding: the deduced call gives a class, and the scalar is read by its conversion function. A made
// body holds no record of that conversion, so this one replays by that name; a member call on such a result is made.
#include <cstdio>

template <class T> struct Wrap {
    T v;
    Wrap(T x) : v(x) {}
    operator T() const { return v; }
    T get() const { return v; }
};
template <class T> Wrap<T> wrap(T x) { return Wrap<T>(x); }

template <class T> struct User {
    template <class U> T direct(U u) { T t = wrap(u); return t; }
    template <class U> T summed(U u) { return wrap(u) + 1; }
    template <class U> T called(U u) { return wrap(u).get(); }
};

int main() {
    User<int> i;
    std::printf("%d %d %d\n", i.direct((short)4), i.summed((short)5), i.called((short)6));
    return 0;
}
