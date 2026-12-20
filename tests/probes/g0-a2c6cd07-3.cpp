#include <cstdio>
#include <string>
struct In { int id; In(int x = 4) : id(x) {} };
In globalIn(8);
In makeIn(int k) { return In(k * 2); }
struct D1 { int v; D1(In c = In()) : v(c.id) {} };
struct D2 { int v; D2(In c = In(9)) : v(c.id) {} };
struct D3 { int v; D3(In c = globalIn) : v(c.id) {} };
struct D4 { int v; D4(In c = makeIn(5)) : v(c.id) {} };
struct D5 { int v; D5(const In &c = In()) : v(c.id) {} };
struct D6 { int v; D6(std::string s = "abc", In c = In(2)) : v((int)s.size() + c.id) {} };
struct D7 { int v; D7(int a = In().id, int b = makeIn(1).id) : v(a * 10 + b) {} };
struct D8 { int v; D8(D1 d = D1()) : v(d.v + 100) {} };
template <class V> struct Table {
    V fresh() { return V(); }
    int local() { V v = V(); return v.v; }
    int arg() { return take(V()); }
    int assign() { V v; v.v = -1; v = V(); return v.v; }
    static int take(const V &v) { return v.v + 1000; }
};
template <class V> int all() { Table<V> t; return t.fresh().v + t.local() * 10 + t.arg() * 100; }
int main() {
    printf("%d %d %d %d\n", all<D1>(), all<D2>(), all<D3>(), all<D4>());
    printf("%d %d %d %d\n", all<D5>(), all<D6>(), all<D7>(), all<D8>());
    Table<D1> t1; Table<D5> t5; Table<D7> t7;
    printf("%d %d %d\n", t1.assign(), t5.assign(), t7.assign());
    return 0;
}
