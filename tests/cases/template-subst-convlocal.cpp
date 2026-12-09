// R5: <string>'s `operator+(const C *, const basic_string<C> &)` - `Str<C> r(a)` over a `const C *`, where the copy
// constructor is viable only through the converting one and loses to it. No ledger: a returned local's copies are
// elision-dependent (clang's NRVO), and the case prints only values.
#include <cstdio>

template <class C> struct Str {
    C buf[16];
    int n;
    Str(const C *s);
    Str(const Str &o);
    ~Str();
    Str &operator+=(const Str &o);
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

template <class C> Str<C> cat(const C *a, const Str<C> &b) {
    Str<C> r(a);
    r += b;
    return r;
}

int main() {
    Str<char> y("cde");
    Str<char> z = cat("ab", y);
    printf("%d %c %c\n", z.n, z.buf[1], z.buf[4]);
    const int wide[] = { 7, 8, 0 };
    Str<int> u(wide);
    Str<int> v = cat(wide, u);
    printf("%d %d\n", v.n, v.buf[3]);
    return 0;
}
