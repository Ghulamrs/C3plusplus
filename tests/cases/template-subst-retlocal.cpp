// R5: <string>'s operator+ - `Str<C> r(a); r += b; return r;`, a function template whose return type is a class template
// over its parameter: the return type is made under the binding before the `return` is asked. Two specializations, both
// overloads. No ledger: a returned local's copies are elision-dependent (clang's NRVO), and the case prints only values.
#include <cstdio>

template <class C> struct Str {
    C buf[16];
    int n;
    Str(const C *s);
    Str(const Str &o);
    ~Str();
    Str &operator+=(const Str &o);
    Str &operator+=(const C *s);
};
template <class C> Str<C>::Str(const C *s) : n(0) {
    while (s[n] != 0) buf[n] = s[n], n++;
}
template <class C> Str<C>::Str(const Str &o) : n(o.n) {
    for (int i = 0; i < n; i++) buf[i] = o.buf[i];
}
template <class C> Str<C>::~Str() { n = -1; }
template <class C> Str<C> &Str<C>::operator+=(const Str &o) {
    for (int i = 0; i < o.n; i++) buf[n++] = o.buf[i];
    return *this;
}
template <class C> Str<C> &Str<C>::operator+=(const C *s) {
    for (int i = 0; s[i] != 0; i++) buf[n++] = s[i];
    return *this;
}

template <class C> Str<C> cat(const Str<C> &a, const Str<C> &b) {
    Str<C> r(a);
    r += b;
    return r;
}
template <class C> Str<C> cat(const Str<C> &a, const C *b) {
    Str<C> r(a);
    r += b;
    return r;
}

int main() {
    Str<char> x("ab"), y("cde");
    Str<char> z = cat(x, y);
    Str<char> w = cat(z, "fg");
    printf("%d %d %c %c\n", z.n, w.n, z.buf[2], w.buf[6]);
    const int wide[] = { 7, 8, 0 };
    Str<int> u(wide);
    Str<int> v = cat(u, u);
    printf("%d %d\n", v.n, v.buf[3]);
    return 0;
}
