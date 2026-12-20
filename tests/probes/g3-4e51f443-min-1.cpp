#include <cstdio>
template <class T> struct Wrap {
    T v;
    Wrap(T x) : v(x) {}
    operator T() const { return v; }
};
template <class T> Wrap<T> wrap(T x) { return Wrap<T>(x); }
template <class T> struct User {
    template <class U> T d(U u) { T t = wrap(u); return t; }
};
int main() {
    User<int> i;
    std::printf("%d\n", i.d((short)4));
    return 0;
}
