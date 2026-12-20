#include <cstdio>
struct WithArg { int v; WithArg(int x = 6) : v(x) {} };
template <class E> struct Flow {
    template <class Fn> int others(Fn f) { WithArg w(1); w = WithArg(); return w.v + f(0); }
};
static int idf(int k) { return k; }
int main() {
    Flow<int> g;
    printf("%d\n", g.others(idf));
    return 0;
}
