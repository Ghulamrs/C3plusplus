// `int (&r)(x);` declares r bound to x: after a declarator in parentheses, `(x)` holds no parameter, x being no type ([dcl.ambig.res]/1).
#include <cstdio>
int main() {
    int x = 3;
    int (&r)(x);
    int (*p)(&x);
    r = 4;
    std::printf("%d %d\n", x, *p);
    return 0;
}
