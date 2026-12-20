#include <cstdio>
template <class T> struct Sp {
    T *p;
    template <class U> explicit Sp(U *q) : p(q) {}
    Sp(const Sp &o) : p(o.p) {}
    template <class U> Sp(const Sp<U> &o) : p(o.p) {}
};
template <class T, class A> Sp<T> make(A a) { return Sp<T>(new T(a)); }
struct Base { int v; Base(int x) : v(x) {} };
struct Der : Base { Der(int x) : Base(x * 3) {} };
int main() {
    Sp<Base> d = make<Der>(4);
    std::printf("%d\n", d.p->v);
    return 0;
}
