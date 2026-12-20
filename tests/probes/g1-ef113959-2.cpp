#include <cstdio>
#include <memory>
#include <utility>
int made = 0, gone = 0, freed = 0;
struct Tr {
    int v;
    Tr(int x = 0) : v(x) { ++made; }
    Tr(const Tr &o) : v(o.v) { ++made; }
    Tr(Tr &&o) : v(o.v) { ++made; o.v = -1; if (v == 13) throw 13; }
    ~Tr() { ++gone; }
};
template <class T, class... A> std::unique_ptr<T> make_owned(A &&...args) { return std::unique_ptr<T>(new T(std::forward<A>(args)...)); }
struct Binary {
    int op; Tr l, r;
    Binary(int op, Tr l, Tr r) : op(op), l(std::move(l)), r(std::move(r)) { if (op == 99) throw 99; }
};
struct Owner {
    std::unique_ptr<Tr> a, b;
    Owner(std::unique_ptr<Tr> a, std::unique_ptr<Tr> b) : a(std::move(a)), b(std::move(b)) {}
};
int main() {
    {
        Tr l(1), r(2);
        try { std::unique_ptr<Binary> a = make_owned<Binary>(99, std::move(l), std::move(r)); } catch (int x) { std::printf("caught %d live=%d freed=%d\n", x, made - gone, freed); }
        Tr t(13), u(4);
        try { std::unique_ptr<Binary> a = make_owned<Binary>(1, std::move(u), std::move(t)); } catch (int x) { std::printf("caught %d live=%d freed=%d\n", x, made - gone, freed); }
        std::unique_ptr<Tr> p(new Tr(5)), q(new Tr(6));
        std::unique_ptr<Owner> o = make_owned<Owner>(std::move(p), std::move(q));
        std::printf("%d %d %d %d live=%d\n", o->a->v, o->b->v, p.get() == nullptr, q.get() == nullptr, made - gone);
    }
    std::printf("live=%d freed=%d\n", made - gone, freed);
    return 0;
}
