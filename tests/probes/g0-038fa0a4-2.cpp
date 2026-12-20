#include <cstdio>
#include <string>
#include <utility>
struct Tag { int n; };
bool operator<(const Tag &a, const Tag &b) { return a.n < b.n; }
template <class T> bool operator>(const T &a, const T &b) { return b < a; }
struct Mut { int n; bool operator<(Mut &o) { n++; return n < o.n; } };
template <class K> struct Hold {
    K key; mutable K alt; K *link; K arr[2];
    bool lt(const Hold &o) const { return key < o.key; }
    bool gt(const Hold &o) const { return key > o.key; }
    bool altlt(const Hold &o) const { return alt < o.alt; }
    bool linklt(const Hold &o) const { return *link < *o.link; }
    bool arrlt(const Hold &o) const { return arr[1] < o.arr[0]; }
    template <class U> bool cross(const Hold<U> &o) const { return key < o.key; }
};
template <class P> int viaPtr(const P *a, const P *b) { return (a->first < b->first) + (a->second < b->second) * 2 + (a->first == b->first) * 4; }
template <class A, class B> int viaPair(const std::pair<A, B> &a, const std::pair<A, B> &b) { return (a.first < b.first) + (b.first < a.first) * 2 + (a.second < b.second) * 4 + ((a.first < b.first) == (a.second < b.second)) * 8; }
template <class H> int mut(H &a, H &b) { int r = a.key < b.key; return r * 100 + a.key.n; }
int main() {
    Tag t1 = {1}, t2 = {2};
    Hold<Tag> a = {t1, t2, &t2, {t1, t2}}, b = {t2, t1, &t1, {t2, t1}};
    Hold<std::string> s = {"a", "z", 0, {"m", "n"}}, u = {"b", "y", 0, {"o", "p"}};
    s.link = &u.key; u.link = &s.key;
    printf("%d %d %d %d %d %d\n", a.lt(b), a.gt(b), a.altlt(b), a.linklt(b), a.arrlt(b), a.cross(b));
    printf("%d %d %d %d %d %d\n", s.lt(u), s.gt(u), s.altlt(u), s.linklt(u), s.arrlt(u), s.cross(u));
    std::pair<std::string, Tag> p("ab", t1), q("ab", t2);
    std::pair<Tag, std::string> r(t2, "x"), w(t1, "y");
    printf("%d %d %d %d\n", viaPtr(&p, &q), viaPair(p, q), viaPair(r, w), viaPtr(&r, &w));
    Mut m1 = {1}, m5 = {5};
    Hold<Mut> hm = {m1, m1, 0, {m1, m1}}, hn = {m5, m5, 0, {m5, m5}};
    printf("%d\n", mut(hm, hn));
    return 0;
}
