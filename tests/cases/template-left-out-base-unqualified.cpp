// M8.1, the review's M1: [temp.dep]/3 - unqualified lookup never looks in a
// dependent base, at the definition or the instantiation, so `nb` is not
// declared and clang refuses both uses (10:15 and 10:32). cxx1 once replayed the
// body with B<int> complete and found nb (printed 1); since R4-b's first half
// (ed328933) the read refuses it at the definition, as clang does (tests/open until m8r4e).
#include <cstdio>
template <class T> struct B { int nb; B() : nb(0) {} };
int g(int v) { return v; }
template <class T> struct C : B<T> {
    int f() { nb = 1; return g(nb); }
};
int main() {
    C<int> c;
    std::printf("%d\n", c.f());
    return 0;
}
