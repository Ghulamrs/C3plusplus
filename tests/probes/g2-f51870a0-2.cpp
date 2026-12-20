#include <cstdio>
static int ctor, dtor;
struct Id { int v; Id(int x) : v(x) { ctor++; } ~Id() { dtor++; } };
struct Triv { int a, b; };
struct Group {
    int n;
    Group(int k) : n(k) {}
    Id make() const { Id i(n); return i; }
    Id makeK(int k) const { return Id(n + k); }
    Triv triv() const { Triv t = { n, n + 1 }; return t; }
    void set(int k) { n = k; }
};
struct Ptr { Group *p; Group *operator->() const { return p; } };
template <class T> int viaArrow(T k) {
    Group h(1);
    Ptr q = { &h };
    q->set(static_cast<int>(k));
    Id i = q->make();
    Triv t = q->triv();
    return i.v + t.b * 10;
}
template <class T> int viaDot(T k) {
    Group h(static_cast<int>(k));
    Id i = h.make();
    Id j = h.makeK(2);
    return i.v + j.v * 10;
}
template <class G> int viaBound(const G &g) { Id i = g.make(); Triv t = g.triv(); return i.v + t.a * 10; }
template <class T> int temp(T k) { Group h(static_cast<int>(k)); Ptr q = { &h }; return q->make().v + h.makeK(1).v + q->triv().b; }
int main() {
    int a = viaArrow(8L);  std::printf("%d c%d d%d\n", a, ctor, dtor);
    int b = viaDot(3L);    std::printf("%d c%d d%d\n", b, ctor, dtor);
    Group g(4);
    int c = viaBound(g);   std::printf("%d c%d d%d\n", c, ctor, dtor);
    int d = temp(5);       std::printf("%d c%d d%d\n", d, ctor, dtor);
    return 0;
}
