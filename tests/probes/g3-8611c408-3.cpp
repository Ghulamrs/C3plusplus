#include <cstdio>
#include <string>
#include <vector>
struct S { std::string s; S(const char *c) : s(c) {} };
bool operator==(const S &a, const S &b) { return a.s == b.s; }
template <class It> struct Rev {
    It it;
    explicit Rev(It i) : it(i) {}
    It base() const { return it; }
    Rev &operator++() { --it; return *this; }
};
template <class It> bool operator==(const Rev<It> &a, const Rev<It> &b) { return a.base() == b.base(); }
template <class It> bool operator!=(const Rev<It> &a, const Rev<It> &b) { return a.base() != b.base(); }
template <class It> bool operator<(const Rev<It> &a, const Rev<It> &b) { return b.base() < a.base(); }
template <class It> long operator-(const Rev<It> &a, const Rev<It> &b) { return b.base() - a.base(); }
template <class T> struct Named {
    T v;
    Named(T x) : v(x) {}
    std::string name() const { return std::string(1, (char)('a' + (int)v)); }
    S tag() const { return S(v > 2 ? "big" : "small"); }
    std::vector<T> list() const { return std::vector<T>(2, v); }
};
template <class T> bool sameName(const Named<T> &a, const Named<T> &b) { return a.name() == b.name(); }
template <class T> bool lessName(const Named<T> &a, const Named<T> &b) { return a.name() < b.name() || a.name() + "x" == b.name() + "x"; }
template <class T> bool sameTag(const Named<T> &a, const Named<T> &b) { return a.tag() == b.tag(); }
template <class T> bool sameList(const Named<T> &a, const Named<T> &b) { return a.list() == b.list() && !(a.list() != b.list()); }
int main() {
    int arr[5] = { 1, 2, 3, 4, 5 }; std::vector<double> v(4, 1.5);
    Rev<int *> a(arr + 4), e(arr - 1 + 1), a2(arr + 4); Rev<std::vector<double>::iterator> va(v.end()), vb(v.begin());
    int n = 0; for (Rev<int *> i = a; i != e; ++i) n += *i.base();
    Named<int> p(1), q(3), r(1); Named<long long> lp(4), lq(4); Named<char> cp(2), cq(0);
    std::printf("%d %d %d %d %ld %d %d %d %d %d %d %d %d %d %d\n", n, (int)(a == a2), (int)(a == e), (int)(a < e), e - a, (int)(va != vb), (int)(va == va), (int)sameName(p, q), (int)sameName(p, r), (int)lessName(p, q), (int)lessName(q, p), (int)sameTag(p, q), (int)sameTag(lp, lq), (int)sameList(cp, cq), (int)sameList(p, r));
    return 0;
}
