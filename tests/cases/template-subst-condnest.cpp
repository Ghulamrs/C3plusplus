// A member of a class template whose `?:` has a nested `?:` arm, as basic_string's compare: scalar arms of one type,
// arithmetic arms by the usual conversions, and two lvalue arms of one type (an lvalue the outer arm reads).
#include <stdio.h>

template <class C> int cmpn(const C *a, const C *b, int n) {
    for (int i = 0; i < n; i++)
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    return n;
}

template <class T> struct Seq {
    T v[4];
    int n;
    int compare(const Seq &o) const {
        int r = 0;
        for (int i = 0; r == 0 && i < n && i < o.n; i++) r = v[i] < o.v[i] ? -1 : v[i] > o.v[i] ? 1 : 0;
        return r != 0 ? r : n < o.n ? -1 : n == o.n ? 0 : 1;
    }
    T pick(int i, int j) const {
        const T &a = v[i], &b = v[j];
        return i < 0 ? v[0] : i < j ? a : b;
    }
    double mix(bool a, bool b) const { return a ? v[0] : b ? 2.5 : n; }
    int head(const Seq &o) const { return cmpn(v, o.v, n < o.n ? n : o.n); }
};

int main() {
    Seq<int> s, t;
    s.n = 3; t.n = 2;
    for (int i = 0; i < 4; i++) s.v[i] = t.v[i] = i * 3;
    printf("%d %d %d\n", s.compare(t), t.compare(s), s.compare(s));
    printf("%d %d %d\n", s.pick(-1, 2), s.pick(1, 2), s.pick(2, 1));
    printf("%g %g %g\n", s.mix(true, false), s.mix(false, true), s.mix(false, false));
    t.v[1] = 7;
    printf("%d %d %d\n", s.head(s), s.head(t), t.head(s));
    return 0;
}
