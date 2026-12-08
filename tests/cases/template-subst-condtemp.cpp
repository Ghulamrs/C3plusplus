// R5: `c ? a : b` whose condition builds a class temporary - built whatever arm is taken, so made with no guard; a
// temporary built inside an arm still replays by name. On the ledger. Map's and Set's count are include/'s shapes.
#define LF_BALANCE_ONLY
#include "lifetime.h"

struct L { int v; L(); L(int n); L(const L &o); ~L(); };
L::L() : v(0) { lfBuilt(this, "L"); }
L::L(int n) : v(n) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

static bool two(const L &l) { return l.v == 2; }
static L mk(int n) { return L(n); }

// `t_.find(k) == t_.end()`: two class prvalues compared by the iterator's member operator== (include/unordered_map's count).
struct It { const int *p; bool operator==(const It &o) const { return p == o.p; } };
struct Tab {
    int x[3];
    It find(int k) const { It i; i.p = x + 3; for (int q = 0; q < 3; q++) if (x[q] == k) { i.p = x + q; break; } return i; }
    It end() const { It i; i.p = x + 3; return i; }
};
template <class T> struct Map {
    T t_;
    int count(int k) const { return t_.find(k) == t_.end() ? 0 : 1; }
};

template <class T> struct Box {
    T a_;
    int b_, c_;
    int byArg(int n) const { return two(T(n)) ? b_ : c_; }
    int byCall(int n) const { return mk(n).v == 2 ? b_ : c_; }
    int arm(bool c) const { return c ? a_.v : T(5).v; }
};

// `t.findLink(k) != t.end().link()`: a member read on a condition's class temporary (include/map's count).
struct Link { int key; };

template <class K>
struct Iter {
    Link *at;
    Iter(Link *a) : at(a) {}
    Link *link() const { return at; }
    bool operator==(const Iter &o) const { return at == o.at; }
};

template <class K>
struct Tree {
    Link *items;
    int n;
    void add(K k) { items[n].key = (int)k; n++; }
    Link *findLink(const K &k) { for (int i = 0; i < n; i++) if (items[i].key == (int)k) return &items[i]; return items + 4; }
    Iter<K> end() { return Iter<K>(items + 4); }
    Iter<K> find(const K &k) { return Iter<K>(findLink(k)); }
};

template <class K>
struct Set {
    Tree<K> t;
    void put(K k) { t.add(k); }
    int count(const K &k) { return t.findLink(k) != t.end().link() ? 1 : 0; }
    int has(const K &k) { return t.find(k) == t.end() ? 0 : 1; }
};

int main() {
    lfWatch();
    {
        Box<L> bx;
        bx.a_.v = 3; bx.b_ = 10; bx.c_ = 20;
        printf("%d %d %d %d\n", bx.byArg(2), bx.byArg(3), bx.byCall(2), bx.byCall(4));
        printf("%d %d\n", bx.arm(true), bx.arm(false));
    }
    Map<Tab> m;
    m.t_.x[0] = 4; m.t_.x[1] = 5; m.t_.x[2] = 6;
    printf("%d %d %d\n", m.count(5), m.count(7), m.count(4));
    Link la[4], lb[4];
    Set<int> a;
    a.t.items = la; a.t.n = 0;
    a.put(3); a.put(7);
    printf("%d %d %d %d\n", a.count(3), a.count(4), a.has(7), a.has(8));
    Set<char> b;
    b.t.items = lb; b.t.n = 0;
    b.put('x');
    printf("%d %d %d %d\n", b.count('x'), b.count('y'), b.has('x'), b.has('z'));
    return 0;
}
