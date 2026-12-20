#include <cstdio>
#include <utility>
#include <new>
int cp = 0, mv = 0, bcp = 0, bmv = 0;
struct Base { int b; Base(int x) : b(x) {} Base(const Base &o) : b(o.b) { bcp++; } Base(Base &&o) : b(o.b) { o.b = 0; bmv++; } virtual ~Base() {} virtual int id() const { return b; } };
struct Der : Base { int d; Der(int x, int y) : Base(x), d(y) {} int id() const { return b * 10 + d; } };
struct Wide : Base { int w; Wide(int x) : Base(x), w(1) {} Wide(const Der &d) : Base(d.b + 500), w(2) { cp++; } Wide(Der &&d) : Base(d.b + 900), w(3) { mv++; } int id() const { return b * 10 + w; } };
template <class T> struct Arena {
    char buf[64]; T *last;
    template <class U> T *put(U u) { return last = new (buf) T(std::move(u)); }
    T *again(T t) { return last = new (buf) T(std::move(t)); }
    template <class U> Base *heap(U u) { return new T(std::move(u)); }
    T *arr(T t) { T *a = new T(std::move(t)); T *b = new T(std::move(*a)); delete a; return b; }
};
int main() {
    Arena<Der> ad; Arena<Wide> aw; Arena<Base> ab;
    Der d(1, 2);
    int r0 = ad.put(d)->id(), r1 = ad.again(d)->id();
    int r2 = aw.put(d)->id(), r3 = aw.put(Wide(7))->id();
    Base *h1 = ad.heap(d), *h2 = aw.heap(d), *h3 = ab.heap(d), *h4 = aw.heap(Wide(8));
    Der *a2 = ad.arr(d);
    int r4 = h1->id(), r5 = h2->id(), r6 = h3->id(), r7 = h4->id(), r8 = a2->id();
    delete h1; delete h2; delete h3; delete h4; delete a2;
    std::printf("%d %d %d %d %d %d %d %d %d\n", r0, r1, r2, r3, r4, r5, r6, r7, r8);
    std::printf("%d %d %d %d\n", cp, mv, bcp, bmv);
    return 0;
}
