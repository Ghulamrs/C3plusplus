// valid: protected operator= of a base, used by the derived class's implicit and written assignment
extern "C" int printf(const char *, ...);
struct B {
    int n;
    B() : n(1) { }
protected:
    B &operator=(const B &o) { n = o.n + 1; return *this; }
};
struct D : B { int m; D() : m(0) { } };
struct W : B { W &operator=(const W &o) { B::operator=(o); return *this; } void take(const W &o) { *this = o; } };
struct K {
    int n;
    K() : n(0) { }
    void same(const K &o) { *this = o; }
    static void copy(K &a, const K &b) { a = b; }
    friend struct F;
    friend void g(K &a, const K &b);
    struct In { static void copy(K &a, const K &b) { a = b; } };
private:
    K &operator=(const K &o) { n = o.n + 5; return *this; }
};
struct F { static void copy(K &a, const K &b) { a = b; } };
void g(K &a, const K &b) { a = b; }
struct E { int first; K second; };
template <class T> int keep(const T &e) { K last; F::copy(last, e.second); K::copy(last, e.second); return last.n; }
int main() {
    D a, b; b.n = 7; a = b;
    W x, y; y.n = 20; x = y; x.take(y);
    K k, l; l.n = 3; F::copy(k, l); g(k, l); K::In::copy(k, l); k.same(l);
    E e; e.second.n = 1;
    printf("%d %d %d %d\n", a.n, x.n, k.n, keep(e));
    return 0;
}
