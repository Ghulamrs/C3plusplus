// A class template's data member bounded by `sizeof(T)` over no value parameter, made from the read under -templates=subst:
// the bound folded under the binding's types, as the replay lays it; a union, a struct, a bound past a subtraction.
#include <cstdio>

template <class T> union Raw {
    T v;
    unsigned char bytes[sizeof(T)];
    Raw(T x);
    int low() const { return bytes[0]; }
};

template <class T> Raw<T>::Raw(T x) : v(x) {}

template <class T> struct Pad {
    char tag;
    T m[sizeof(T) - 1];
    short tail;
    int count() const { return static_cast<int>(sizeof m / sizeof m[0]); }
    T last() const { return m[count() - 1]; }
};

int main() {
    Raw<int> a(0x1234);
    Raw<short> b(7);
    std::printf("%d %d %d %d\n", a.low(), b.low(), static_cast<int>(sizeof(Raw<int>)), static_cast<int>(sizeof(Raw<double>)));
    Pad<int> p;
    p.tag = 'p';
    for (int i = 0; i < p.count(); i++) p.m[i] = 10 * i;
    p.tail = 9;
    Pad<short> q;
    q.m[0] = 4;
    std::printf("%d %d %d %d %d\n", p.count(), p.last(), q.count(), q.last(), static_cast<int>(sizeof(Pad<int>)));
    return 0;
}
