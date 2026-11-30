// R5-b: an element or `*p` of a name as a member's object - `a[i].m` of an array member, `(*p).m`, `p[i].m`,
// `p[i]->m` and `(*pp)->m` - and a destructor called by name through the parameter, of a scalar and a plain class.
#include <cstdio>

struct P { int x; double y; };
struct Q { int v; };

template <class T> struct Box {
    T items_[3];
    T *ptr_;
    T **pp_;
    int sum() const { return items_[0].x + items_[1].x + items_[2].x; }
    double first() const { return (*ptr_).y + ptr_[1].y; }
    int viaPP() const { return pp_[0]->x + (*pp_)->x * 10; }
    void bump(int i) { items_[i].x += 5; (*ptr_).x = items_[i].x; }
};

template <class T> struct Store {
    T *p_;
    int n_;
    void drop() { while (n_ != 0) { n_--; p_[n_].~T(); } }
    void drop1() { (*p_).~T(); }
};

int main() {
    P a[2] = { { 1, 1.5 }, { 2, 2.25 } };
    P *pa = &a[0];
    Box<P> b;
    b.items_[0].x = 3; b.items_[1].x = 4; b.items_[2].x = 5;
    b.ptr_ = a;
    b.pp_ = &pa;
    std::printf("%d %g %d\n", b.sum(), b.first(), b.viaPP());
    b.bump(1);
    std::printf("%d %d\n", b.items_[1].x, a[0].x);
    int xs[3] = { 7, 8, 9 };
    Store<int> si;
    si.p_ = xs; si.n_ = 3;
    si.drop(); si.drop1();
    Q qs[2] = { { 11 }, { 12 } };
    Store<Q> sq;
    sq.p_ = qs; sq.n_ = 2;
    sq.drop(); sq.drop1();
    std::printf("%d %d %d %d\n", si.n_, sq.n_, xs[2], qs[1].v);
    return 0;
}
