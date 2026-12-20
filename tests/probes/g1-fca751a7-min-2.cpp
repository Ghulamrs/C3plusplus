#include <cstdio>
template <class T> struct Gen { T t; int n; Gen(T t = T(), int n = 9) : t(t), n(n) {} };
template <class T> T *fresh() { return new T(); }
int main() {
    Gen<int> *g = fresh<Gen<int> >();
    std::printf("%d\n", g->t + g->n);
    delete g;
    return 0;
}
