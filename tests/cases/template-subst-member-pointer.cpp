// [expr.mptr.oper] made from the definition's read: `.*` and `->*` over dependent operands, a data member's lvalue read and
// written, const with its object, and a member function called through a pointer; a base's member is left to the replay.
extern "C" int printf(const char *, ...);
struct A { int a; double d; bool b; int twice() { return a * 2; } int plus(int n) const { return a + n; } };
struct D : A { int e; };
struct V { virtual int g(int n) { return n; } virtual ~V() {} int k; };
struct W : V { int g(int n) { return n * 2; } };
enum C { red, green };
int operator+(C, int) { return 70; }
struct S { C c; };
struct L { int pad; };
struct R { int r; int get() const { return r; } };
struct M : L, R { int m; int both() { return m * 100 + r; } };

template <class T, class F> F get(T &t, F T::*p) { F x = t.*p; if (t.*p) x = (t.*p); return x; }
template <class T> int base(T &t, int A::*p) { return t.*p * 2; }
template <class T, class F> int call(T &t, F f, int n) { int r = (t.*f)(n); return r == 0 ? 0 : r * 100 + ((&t)->*f)(n + 1); }
template <class T, class F> int arrow(T *t, F f, short n) { return (t->*f)(n) - 1; }
template <class T> int add(T &t, C T::*p) { return t.*p + 1; }
template <class T, class F> int none(T &t, F f) { return (t.*f)(); }
template <class T> int step(T &t, int T::*p) {
    ++(t.*p);
    (t.*p)++;
    t.*p <<= 2;
    int *q = &(t.*p);
    *q += 1;
    return -(t.*p);
}
template <class T> struct Holder {
    T v;
    const T *c;
    int T::*p;
    int one() const { return v.*p + c->*p; }
    void set(int n) { v.*p = n; this->v.*p -= 1; }
    int peek() const { int n = v.*p; return n < 3 ? 0 : -(c->*p); }
};

int main() {
    A a;
    a.a = 5; a.d = 2.5; a.b = true;
    D d;
    d.a = 6;
    W w;
    S s;
    s.c = green;
    M m;
    m.r = 3; m.m = 4;
    printf("%d %.1f %d %d\n", get(a, &A::a), get(a, &A::d), static_cast<int>(get(a, &A::b)), base(d, &A::a));
    printf("%d %d\n", arrow(&w, &V::g, 7), arrow(static_cast<V *>(&w), &V::g, 7));
    printf("%d %d %d\n", add(s, &S::c), none(m, &M::both), none(m, &R::get));
    const int stepped = step(a, &A::a);
    printf("%d %d %d\n", stepped, a.a, call(a, &A::plus, 3));
    Holder<A> h;
    h.v = a; h.c = &a; h.p = &A::a;
    h.set(9);
    printf("%d %d %d\n", h.one(), h.peek(), h.v.a);
    return 0;
}
