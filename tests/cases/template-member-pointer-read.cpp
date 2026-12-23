// [expr.mptr.oper] in a template: `.*` and `->*` over an object, a pointer or a member pointer of dependent type.
extern "C" int printf(const char *, ...);
struct A { int a; double d; int twice() { return a * 2; } int plus(int n) const { return a + n; } };
struct B { long a; };
template <class T> int object(T t, int A::*p) { return t.*p + 1; }
template <class T> int pointer(T *t, int A::*p) { t->*p += 5; return t->*p; }
template <class P> int member(A &a, const A *q, P p) { return (int)(a.*p) * 10 + (int)(q->*p); }
template <class C, class M> M both(const C &c, M C::*p) { return c.*p; }
template <class T, class F> int call(T &t, F f) { return (t.*f)() + ((&t)->*f)(); }
template <class T, class F> int with(const T &t, F f, int n) { return (t.*f)(n); }
template <class T> struct Holder {
    T value; int T::*which;
    int get() { return value.*which; }
    void set(T *t, int v) { t->*which = v; }
};
int main() {
    A a; a.a = 3; a.d = 7.5;
    B b; b.a = 40;
    const int before = object(a, &A::a), changed = pointer(&a, &A::a);
    printf("%d %d %d\n", before, changed, a.a);
    printf("%d %d\n", member(a, &a, &A::a), member(a, &a, &A::d));
    printf("%d %.1f %ld\n", both(a, &A::a), both(a, &A::d), both(b, &B::a));
    printf("%d %d\n", call(a, &A::twice), with(a, &A::plus, 4));
    Holder<A> h; h.value = a; h.which = &A::a;
    h.set(&a, 11);
    printf("%d %d\n", h.get(), a.a);
    return 0;
}
