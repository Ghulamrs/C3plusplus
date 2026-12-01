// [expr.sizeof], [temp.dep.expr]/3: a `sizeof` whose operand depends on a template parameter is the bound type's size,
// a constant of the instance - of T, of T[N], of a member, of an expression over T; and one the read folded, `sizeof(int)`.
// [lex.bool], [lex.nullptr]: `true`, `false` and `nullptr` in a body made under the binding.
#include <cstdio>
struct Pair { int a; short b; };
struct Big { double d[3]; char c; };
template <class T> int ofType() { return (int) sizeof(T); }
template <class T, int N> int ofArray() { return (int) sizeof(T[N]) + (int) sizeof(T[2]); }
template <class T> int ofMember(const T &t) { return (int) sizeof(t.b); }
template <class T> int ofExpr(T x) { T *p = &x; return (int) (sizeof x + sizeof(*p) * 10 + sizeof(x + 1) * 100); }
template <class T> int folded(T) { return (int) sizeof(int); }
template <class T> int words(T *p) { bool b = false; if (p == nullptr) b = true; T *q = nullptr; if (q == p) return 2; return b ? 1 : 0; }
template <class T> struct Holder {
    T v[4];
    int twice() const { return (int) sizeof(T) * 2; }
    int all() const { return (int) sizeof v; }
};
int main() {
    std::printf("%d %d %d %d\n", ofType<char>(), ofType<int>(), ofType<Pair>(), ofType<Big>());
    std::printf("%d %d\n", ofArray<short, 5>(), ofArray<Pair, 3>());
    Pair p = { 1, 2 };
    std::printf("%d\n", ofMember(p));
    std::printf("%d %d %d\n", ofExpr('c'), ofExpr((short) 3), ofExpr(2.5));
    std::printf("%d\n", folded(1));
    int i = 0;
    std::printf("%d %d %d\n", words(&i), words<Pair>(&p), words<short>(0));
    Holder<short> hs;
    Holder<double> hd;
    std::printf("%d %d %d %d\n", hs.twice(), hs.all(), hd.twice(), hd.all());
    return 0;
}
