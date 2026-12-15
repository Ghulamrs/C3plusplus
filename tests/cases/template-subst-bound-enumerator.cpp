#include <cstdio>
struct Ent {
    enum Kind { Inst = 3, Label = 7 } kind;
    int w;
};
struct Other {
    enum { Inst = 11, Label = 13 };
    int kind, w;
};
template <class E> struct Pick {
    int score(const E &e) const { return e.kind == E::Inst ? e.w : E::Label; }
    int both() const { return E::Inst * 100 + E::Label; }
};
int main() {
    Ent a = { Ent::Inst, 5 }, b = { Ent::Label, 6 };
    Other o = { 11, 2 }, q = { 1, 2 };
    Pick<Ent> p;
    Pick<Other> r;
    std::printf("%d %d %d %d %d %d\n", p.score(a), p.score(b), p.both(), r.score(o), r.score(q), r.both());
}
