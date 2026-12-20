#include <cstdio>
struct Pod { int a, b; ~Pod() {} };
template <class T> const T *freshConst() { return new const T(); }
int main() {
    const Pod *k = freshConst<Pod>();
    printf("%d\n", k->a + k->b);
    delete k;
    return 0;
}
