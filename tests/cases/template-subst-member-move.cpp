// std::move and std::forward over a class template's own data members, by name and `m[i]` of an array or a pointer member:
// each an lvalue of the member's type under the binding (R5), so the move constructor and move assignment answer.
#include <utility>
#include "lifetime.h"

struct M {
    int v;
    M();
    M(const M &o);
    M(M &&o);
    ~M();
    M &operator=(const M &o);
    M &operator=(M &&o);
};
M::M() : v(0) { lfBuilt(this, "M"); }
M::M(const M &o) : v(o.v) { printf("copy %d\n", v); lfBuilt(this, "M"); }
M::M(M &&o) : v(o.v) { printf("move %d\n", v); o.v = -1; lfBuilt(this, "M"); }
M::~M() { lfGone(this, "M"); }
M &M::operator=(const M &o) { v = o.v; printf("copy= %d\n", v); return *this; }
M &M::operator=(M &&o) { v = o.v; printf("move= %d\n", v); o.v = -1; return *this; }

template <class T> struct Box {
    T items[3];
    T one;
    T *p;
    Box();
    void shift();
    void take(T &out);
    void give(T &out);
    void rotate();
};
template <class T> Box<T>::Box() : p(items) {}
template <class T> void Box<T>::shift() {
    items[0] = std::move(items[1]);
    one = std::move(items[2]);
}
template <class T> void Box<T>::take(T &out) { out = std::move(one); }
template <class T> void Box<T>::give(T &out) { out = std::forward<T>(items[0]); }
template <class T> void Box<T>::rotate() { p[2] = std::move(p[0]); one = std::forward<T>(p[1]); }

int main() {
    lfWatch();
    Box<int> bi;
    bi.items[0] = 1;
    bi.items[1] = 2;
    bi.items[2] = 3;
    bi.one = 0;
    bi.shift();
    printf("%d %d %d %d\n", bi.items[0], bi.items[1], bi.items[2], bi.one);
    int k = 0;
    bi.take(k);
    printf("%d\n", k);
    bi.give(k);
    printf("%d\n", k);
    bi.rotate();
    printf("%d %d\n", bi.items[2], bi.one);
    {
        Box<M> bm;
        bm.items[0].v = 4;
        bm.items[1].v = 5;
        bm.items[2].v = 6;
        bm.one.v = 7;
        bm.shift();
        printf("%d %d %d %d\n", bm.items[0].v, bm.items[1].v, bm.items[2].v, bm.one.v);
        M out;
        bm.take(out);
        printf("%d %d\n", out.v, bm.one.v);
        bm.give(out);
        printf("%d %d\n", out.v, bm.items[0].v);
        bm.rotate();
        printf("%d %d %d\n", bm.items[2].v, bm.one.v, bm.items[1].v);
    }
    return 0;
}
