// A partial specialization's members defined out of line beside the primary's, each taken to its own class ([temp.class.spec.mfunc]).
extern "C" int printf(const char *, ...);
template <class A, class B> struct Two { A a; B b; Two(A x, B y); ~Two(); int sum() const; static int n; };
template <class A, class B> Two<A, B>::Two(A x, B y) : a(x), b(y) {}
template <class A, class B> Two<A, B>::~Two() { printf("P%d ", (int)a); }
template <class A, class B> int Two<A, B>::sum() const { return a + b; }
template <class A, class B> int Two<A, B>::n = 5;
template <class A, class B> struct Two<const A, B> { const A a; B b; int only; struct In { int f(); }; Two(A x, B y); ~Two(); int sum() const; static int n; };
template <class A, class B> Two<const A, B>::Two(A x, B y) : a(x * 10), b(y), only(7) {}
template <class A, class B> Two<const A, B>::~Two() { printf("C%d ", (int)a); }
template <class A, class B> int Two<const A, B>::sum() const { return a + b + only; }
template <class A, class B> int Two<const A, B>::n = 6;
template <class A, class B> int Two<const A, B>::In::f() { return sizeof(A) == 4 ? 11 : 12; }
template <class X> struct Two<X *, X *> { X *p; Two(X *q); int sum() const; typedef X type; type get(); };
template <class Y> Two<Y *, Y *>::Two(Y *q) : p(q) {}
template <class Y> int Two<Y *, Y *>::sum() const { Y v = *p; return v * 2; }
template <class Y> typename Two<Y *, Y *>::type Two<Y *, Y *>::get() { return *p; }
int main() {
    Two<int, char> p(1, 2); Two<const int, char> q(3, 4); int i = 21; Two<int *, int *> r(&i); Two<const int, char>::In in;
    printf("%d %d %d %d %d %d %d %d %d %d\n", p.a, p.b, q.a, q.b, p.sum(), q.sum(), r.sum(), r.get(), in.f(), Two<int, char>::n + Two<const int, char>::n);
    return 0;
}
