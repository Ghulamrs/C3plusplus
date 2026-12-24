// cx-m87ab: bodies made from the read whose frame is laid as the made body needs it, not as the replay lays it - a virtual call
// through `this` (in a constructor too) and on an object, a virtual destructor by name, a base two steps away at an offset, a null
// pointer to one, `T()` discarded and unwound, a class's own copy returned, static locals of one name, on the ledger.
#include <new>
#define LF_BALANCE_ONLY     // a copy elided is the compiler's choice
#include "lifetime.h"

struct A { int a; A(); virtual ~A(); virtual int tag() const; };
A::A() : a(1) {}
A::~A() {}
int A::tag() const { return a; }
struct B { int b; B(); int twice() const; };
B::B() : b(20) {}
int B::twice() const { return b * 2; }
struct Mid : A, B { int m; Mid(); };
Mid::Mid() : m(3) {}
struct Low : Mid { int l; Low(); ~Low(); int tag() const; };
Low::Low() : l(4) { lfBuilt(this, "Low"); }
Low::~Low() { printf("~Low\n"); lfGone(this, "Low"); }
int Low::tag() const { return l * 100; }

int orNone(const B *p) { return p == 0 ? -1 : p->b; }
int far(const B *p) { return p == 0 ? -1 : p->b + 1; }

template <class T> int onBase(const T &t) { const B &r = t; return t.twice() + r.b; }
template <class T> int through(const T *p) { return orNone(p) * 1000 + far(p); }
template <class T> int tagOf(const T &t) { return t.tag(); }
template <class T> void end(T *p) { p->~T(); }

template <class T> struct Node {
    T v;
    int seen;
    Node(T x) : v(x), seen(0) { seen = kind(); }
    virtual ~Node() {}
    virtual int kind() const { return 1; }
    int asked() const { return kind() * 10 + this->kind(); }
};
template <class T> struct Leaf : Node<T> {
    Leaf(T x) : Node<T>(x) {}
    int kind() const { return 2; }
};

struct Held { int v; Held(); Held(const Held &o); ~Held(); };
static int thrown = 0;
Held::Held() : v(7) { if (thrown == 2) throw 5; lfBuilt(this, "Held"); }
Held::Held(const Held &o) : v(o.v) { lfBuilt(this, "Held"); }
Held::~Held() { lfGone(this, "Held"); }
int boom(int k) { if (thrown == 1) throw k; return k; }

template <class T> int discard(int k) { T one; T(); return one.v + boom(k); }
template <class T> struct Box {
    T v;
    int n;
    Box();
    Box(const Box &o);
    ~Box();
    Box self() const { return *this; }
    Box from(const Box &o) const { return o; }
};
template <class T> Box<T>::Box() : v(), n(1) { lfBuilt(this, "Box"); }
template <class T> Box<T>::Box(const Box &o) : v(o.v), n(o.n + 1) { lfBuilt(this, "Box"); }
template <class T> Box<T>::~Box() { lfGone(this, "Box"); }

template <class T> int count(T v) {
    static int n = 0;
    n++;
    if (v > 0) { static int n = 50; n += 2; return n; }
    { static const int n[] = {7, 8, 9}; return n[1] + static_cast<int>(sizeof(T)); }
}
template <class T> int count(T *v) { static int n = 100; return ++n + (v != 0 ? 1 : 0); }

template <class T> int shade(T v) {
    enum Shade { Dark = 7, Light };
    enum class Side { Left = 2, Right = 5 };
    Shade s = v > 1 ? Light : Dark;
    const Side d = v > 1 ? Side::Right : Side::Left;
    return s * 10 + static_cast<int>(d);
}

int main() {
    lfWatch();
    {
        Low l;
        printf("%d %d %d\n", onBase(l), through(&l), through(static_cast<const Low *>(0)));
        printf("%d %d\n", tagOf<A>(l), tagOf(l));
        double room[sizeof(Low) / sizeof(double) + 1];
        A *p = new (static_cast<void *>(room)) Low;
        end(p);
        Leaf<int> f(3);
        Node<char> n('a');
        printf("%d %d %d %d\n", f.seen, f.asked(), n.seen, n.asked());
        printf("%d\n", discard<Held>(1));
        for (thrown = 1; thrown <= 2; thrown++) {
            try { printf("%d\n", discard<Held>(9)); } catch (int e) { printf("threw %d\n", e); }
        }
        thrown = 0;
        Box<int> b;
        const Box<int> c = b.self();
        printf("%d %d\n", c.n > 1, b.from(c).n > c.n);
    }
    int k = 1;
    for (int i = 0; i < 4; i++) printf("%d ", count(i < 2 ? 1 : 0));
    printf("%d\n", count('\1'));
    for (int i = 0; i < 2; i++) printf("%d ", count(&k));
    printf("\n");
    printf("%d %d\n", shade(1), shade(2.5));
    return 0;
}
