// R5 (m8r5e40): a member call on a parameter whose class the read named over the template's parameter (`const Buf<C> &a`):
// `a.size()`, `a.data()`, `a.at(i)` - basic_string's __cxx1_equal and operator==, made from the typed tree under -templates=subst.
#include <stdio.h>

template <class C> struct Buf {
    C d[8];
    int n;
    Buf(const C *s);
    int size() const { return n; }
    const C *data() const { return d; }
    C at(int i) const { return d[i]; }
};
template <class C> Buf<C>::Buf(const C *s) : n(0) {
    while (s[n] != 0 && n < 7) { d[n] = s[n]; n++; }
    d[n] = 0;
}

template <class C> bool equalTo(const Buf<C> &a, const C *b) {
    const C *d = a.data();
    const int n = a.size();
    for (int i = 0; i < n; i++)
        if (d[i] != b[i]) return false;
    return b[n] == 0;
}
template <class C> int sumOf(const Buf<C> &a) {
    int t = 0;
    for (int i = 0; i < a.size(); i++) t += a.at(i);
    return t;
}

int main() {
    Buf<char> x("abc");
    static const short three[] = { 1, 2, 3, 0 };
    Buf<short> y(three);
    printf("%d %d %d\n", equalTo(x, "abc"), equalTo(x, "abd"), sumOf(x));
    printf("%d %d\n", sumOf(y), y.size());
    return 0;
}
