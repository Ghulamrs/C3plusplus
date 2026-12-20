#include <cstdio>
struct WithArg { int v; WithArg(int x = 6) : v(x) {} };
int main() {
    WithArg w(1);
    w = WithArg();
    printf("%d\n", w.v);
    return 0;
}
