// A local class of a member function names a type nested in that function's class, in its members' signatures and bodies.
#include <stdio.h>
#include <vector>
struct P {
    struct Tok { int v; };
    int run(const std::vector<Tok> &toks);
};
int P::run(const std::vector<Tok> &toks) {
    struct E {
        const std::vector<Tok> &t;
        const Tok &at;
        std::size_t i;
        const Tok &here() const { return i < t.size() ? t[i] : at; }
        Tok copy() const { return here(); }
    };
    Tok z = { 7 };
    E e = { toks, z, 1 };
    E f = { toks, z, 4 };
    return e.here().v * 10 + f.copy().v;
}
int main() { std::vector<P::Tok> v(2); v[1].v = 5; P p; printf("%d\n", p.run(v)); return 0; }
