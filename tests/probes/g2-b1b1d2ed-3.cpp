#include <cstdio>
#include <vector>
struct Base { std::vector<int> bv; int bsz() const { return (int)bv.size(); } };
struct Vt { virtual int size() const { return 1; } virtual ~Vt() {} };
struct Vd : Vt { int size() const { return 2; } };
template <class E> struct Flow : Base {
    std::vector<E> items;
    Vd vd;
    Vt &vref;
    const std::vector<E> *pitems;
    Flow() : vref(vd), pitems(&items) {}
    int own() const { return (int)items.size() + (int)bv.size() + vd.size() + (int)this->items.size(); }
};
template <class E> int touch(Flow<E> &f, const Flow<E> *p) {
    int n = (int)f.bv.size() * 1000 + f.bv[0];
    n += f.vd.size() * 100 + f.vref.size() * 10;
    n += (int)p->items.size() + p->items[0] + (int)p->pitems->size() + (*p->pitems)[1];
    n += (int)(*p).items.size() + (&f)->bv[1] + f.own();
    f.items[0] = f.items[1];
    f.items.push_back(f.items[0]);
    f.items.back() += 1;
    return n + (int)f.items.size() + f.items[2] + f.items.front();
}
template <class E, class F> int two(const Flow<E> &a, const Flow<F> &b) { return (int)a.items.size() * 10 + (int)b.items.size() + (a.items[0] < b.items[0]); }
int main() {
    Flow<int> f;
    f.bv.push_back(3); f.bv.push_back(4);
    f.items.push_back(20); f.items.push_back(30);
    Flow<double> g; g.items.push_back(25.5);
    int a = touch(f, &f);
    std::printf("%d %d\n", a, two(f, g));
    return 0;
}
