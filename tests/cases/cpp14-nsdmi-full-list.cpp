// [dcl.init.aggr] as C++14 has it: a list that names every member of a class with member initialisers sets each
// from the list - locals, a global, a static local, new, a return, an assignment and an argument.
#include <cstdio>
#include <string>
#include <vector>
struct L { long long a; int b; bool f = false; };
struct N { std::string s; bool f = false; };
L g{ 5, 6, true };
L made(int x) { return L{ x, 1, true }; }
L braced(int x) { return { x, 2, true }; }
N named() { return N{ "n", true }; }
int main() {
    L l{ 1, 2, true };
    L m = { 3, 4, true };
    static L s{ 7, 8, true };
    L *p = new L{ 9, 1, true };
    L x;
    x = L{ 4, 3, true };
    std::vector<L> v;
    v.push_back(L{ -8, 4, true });
    std::printf("%lld %lld %lld %lld %lld %d %lld %lld %d\n", l.a, m.a, s.a, g.a, p->a, p->f, x.a, v[0].a, v[0].f);
    std::printf("%lld %d %lld %d %s %d\n", made(10).a, made(10).f, braced(11).a, braced(11).b, named().s.c_str(), named().f);
    delete p;
    return 0;
}
