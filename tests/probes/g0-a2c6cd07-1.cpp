#include <cstdio>
#include <string>
int made = 0, gone = 0, defs = 0;
int nextDef() { return ++defs * 10; }
struct Tmp { int v; Tmp(int x = 1) : v(x) { made++; } Tmp(const Tmp &o) : v(o.v) { made++; } ~Tmp() { gone++; } };
struct Slot { std::string name; int off; const char *tag; Slot(std::string n = std::string("none"), int o = 7, const char *t = nullptr) : name(n), off(o), tag(t) {} };
struct Counted { int id; Counted(int x = nextDef()) : id(x) {} };
struct FromTmp { int v; FromTmp(const Tmp &t = Tmp(5), int k = sizeof(long)) : v(t.v + k + (made - gone) * 100) {} ~FromTmp() {} };
struct Two { int a; double b; Two(int x, double y = 2.5) : a(x), b(y) {} Two(const char *s = "zz", char c = 'q') : a(s[0]), b(c) {} };
struct Expl { int v; explicit Expl(int x = 3, int y = 4) : v(x * y) {} };
struct Chain { int v; Chain(Counted c = Counted(), Tmp t = Tmp(3)) : v(c.id * 1000 + t.v) {} };
template <class A, class B> struct Duo { A k; B v; Duo(const A &a, const B &b) : k(a), v(b) {} };
template <class K, class V> struct Table {
    typedef Duo<K, V> value_type;
    int total(const value_type &p) { return p.k; }
    int add(K k) { return total(value_type(k, V())); }
    V fresh() { return V(); }
    int both() { V a = V(); V b; (void)b; return sizeof(a) > 0 ? 1 : 0; }
    template <class W> int use(W w) { return peek(V(), w); }
    static int peek(const Counted &c, int w) { return c.id + w; }
    static int peek(const FromTmp &f, int w) { return f.v + w; }
    static int peek(const Two &t, int w) { return t.a + (int)t.b + w; }
    static int peek(const Expl &e, int w) { return e.v + w; }
    static int peek(const Chain &c, int w) { return c.v + w; }
    static int peek(const Slot &s, int w) { return s.off + (int)s.name.size() + w + (s.tag == nullptr); }
};
int main() {
    Table<int, Slot> ts; Table<int, Counted> tc; Table<char, FromTmp> tf; Table<long, Two> tt; Table<int, Expl> te; Table<int, Chain> th;
    int a1 = ts.add(1), a2 = tc.add(2), a3 = tf.add('c'), a4 = (int)tt.add(4L), a5 = te.add(5), a6 = th.add(6);
    int b1 = ts.use(1), b2 = tc.use(1), b3 = tf.use(1), b4 = tt.use(1), b5 = te.use(1), b6 = th.use(1);
    printf("%d %d %d %d %d %d | %d %d %d %d %d %d\n", a1, a2, a3, a4, a5, a6, b1, b2, b3, b4, b5, b6);
    int c1 = tc.fresh().id, c2 = tc.fresh().id, c3 = tf.fresh().v, c4 = th.fresh().v, c5 = tt.fresh().a, c6 = ts.both() + tc.both();
    printf("%d %d %d %d %d %d %d %d %d\n", c1, c2, c3, c4, c5, c6, defs, made, gone);
    return 0;
}
