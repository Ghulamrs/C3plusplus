// `new const T()`, `new const T(v)` and `new const T(a)` of a class under a binding: the object is made as `new T`
// makes it and the pointer keeps the const the template wrote.
#include <cstdio>

struct Box {
    int a, b;
    Box() : a(3), b(4) {}
    Box(int k) : a(k), b(k + 1) {}
    Box(const Box &o) : a(o.a + 10), b(o.b) {}
    ~Box() { std::printf("~%d ", a); }
};

template <class T> const T *fresh() { return new const T(); }
template <class T> const T *copyOf(const T &v) { return new const T(v); }
template <class T, class A> const T *from(A a) { const T *p = new const T(a); return p; }

int main() {
    const Box *f = fresh<Box>();
    const Box *c = copyOf(*f);
    const Box *k = from<Box, int>(8);
    std::printf("%d %d %d\n", f->a + f->b, c->a + c->b, k->a + k->b);
    delete k;
    delete c;
    delete f;
    std::printf("\n");
    return 0;
}
