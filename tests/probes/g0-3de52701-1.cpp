#include <cstdio>
template <class T> struct Acc {
    T sum;
    Acc() : sum(0) {}
    template <class F> void add(F f, T v) {
        struct Pair { double in; int times; };
        Pair p; p.in = v; p.times = f(3);
        Pair *q = &p;
        sum += q->in * p.times;
    }
    template <class F> void wide(F f, T v) {
        struct Rec { T held; F fn; char tag[3]; long long big; T *link; };
        Rec r; r.held = v; r.fn = f; r.tag[2] = 'x'; r.big = 1LL << 40; r.link = &r.held;
        Rec copy = r; Rec arr[2]; arr[1] = copy;
        sum += (T)(arr[1].fn(*arr[1].link) + arr[1].tag[2] + (arr[1].big >> 38) + (long long)sizeof(Rec));
    }
    template <class U> int two(U u) {
        struct A { int x; U u; }; struct B { A a; A *p; int n[2]; };
        B b; b.a.x = 4; b.a.u = u; b.p = &b.a; b.n[1] = 9;
        { struct A2 { short s; }; A2 z; z.s = 7; b.n[0] = z.s; }
        return b.p->x + (int)b.p->u + b.n[0] + b.n[1] + (int)sizeof(A) * 100;
    }
    template <class U> U same(U u) { struct Pair { U only; }; Pair p; p.only = u; return p.only; }
    template <class U> static int stat(U u) { struct L { U v; int w; }; L l = {u, 2}; L m = l; return (int)m.v + m.w; }
    int plain(int k) { struct Pair { int in; T t; }; Pair p; p.in = k; p.t = sum; return p.in + (int)p.t; }
};
template <class X> int freeFn(X x) { struct Pair { X a; X b; }; Pair p = {x, x}; Pair *q = &p; q->b = q->a + q->a; return (int)p.b; }
int twiceI(int x) { return x * 2; }
int main() {
    Acc<int> a; Acc<double> d;
    a.add([](int x) { return x * 2; }, 5); a.add([](int x) { return x + 1; }, 2); d.add([](int x) { return x; }, 0.5);
    a.wide(twiceI, 3); d.wide(twiceI, 4.0);
    int t1 = a.two('a'), t2 = a.two(2.5), t3 = d.two(7LL), s1 = a.same(5), s2 = (int)a.same(6.5), s3 = Acc<char>::stat(3L), s4 = Acc<int>::stat('b');
    printf("%d %g %d %d %d %d %d %d %d %d %d\n", a.sum, d.sum, t1, t2, t3, s1, s2, s3, s4, a.plain(1), d.plain(2));
    printf("%d %d %d\n", freeFn(3), freeFn(2.5), freeFn('a'));
    return 0;
}
