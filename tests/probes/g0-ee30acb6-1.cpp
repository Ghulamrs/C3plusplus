#include <cstdio>
struct Arg { int v; };
struct Der : Arg { int w; };
template <class E> struct Box {
    int v = 4;
    mutable int calls = 0;
    int get() const { calls++; return v; }
    int scaled(int k) const { return v * k; }
    int scaled(long k) const { return v * static_cast<int>(k) + 1; }
    int scaled(double k) const { return static_cast<int>(v * k) + 2; }
    int scaled(const char *s) const { return v + s[0]; }
    int scaled(int a, int b = 10) const volatile { return a + b; }
    int twin(int k) const { return 100 + k; }
    int twin(int k) { return 200 + k; }
    int onlyNon(int k) { return 300 + k; }
    int mixed(int k) const { return 400 + k; }
    int mixed(long k) { return 500 + static_cast<int>(k); }
    int byArg(const Arg &a) const { return a.v + 1; }
    int byArg(Arg &a) const { return a.v + 2; }
    static int stat(int k) { return 600 + k; }
    int stat2(int k) const { return stat(k) + 1; }
    virtual int virt(int k) const { return 700 + k; }
    template <class K> int use(K k) { v += 1; return get() + scaled(k); }
    template <class K> int useConst(K k) const { return get() + scaled(k) + twin(1); }
    template <class K> int twins(K k) { return twin(k) + onlyNon(k) + mixed(k) + stat(k) + stat2(k) + virt(k); }
    template <class K> int args(K &k) { const K &c = k; return byArg(k) * 10 + byArg(c) + this->byArg(k) * 100; }
    template <class K> int thisCalls(K k) { const Box &c = *this; return this->scaled(k) + c.scaled(k) * 10 + (*this).twin(k) * 100 + c.twin(k); }
};
template <class E> struct Sub : Box<E> { int virt(int k) const { return 800 + k; } };
int main() {
    Box<int> b; Sub<int> s; const Box<int> cb;
    int a1 = b.use(3), a2 = b.use(2L), a3 = b.use(1.5), a4 = b.use("A"), a5 = b.use('c'), a6 = b.use((short)2), a7 = b.use(2.5f), a8 = b.use(7u);
    printf("%d %d %d %d %d %d %d %d %d\n", a1, a2, a3, a4, a5, a6, a7, a8, b.calls);
    int c1 = cb.useConst(3), c2 = cb.useConst(4L), c3 = b.twins(1), c4 = b.twins(2L), c5 = s.twins(3), c6 = b.thisCalls(2), c7 = b.thisCalls(3L);
    Arg g = {5}; Der d; d.v = 6; d.w = 0; const Arg cg = {7};
    int d1 = b.args(g), d2 = b.args(d), d3 = b.args(cg);
    printf("%d %d %d %d %d %d %d %d %d %d\n", c1, c2, c3, c4, c5, c6, c7, d1, d2, d3);
    return 0;
}
