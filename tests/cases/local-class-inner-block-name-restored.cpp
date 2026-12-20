#include <stdio.h>
struct S { int outer; };
int main() {
    struct S { int a; int b; };
    S s = { 1, 2 };
    {
        struct S { char c; };
        S in = { 'x' };
        printf("%c %d ", in.c, (int)sizeof(S));
    }
    {
        struct S;
        struct S { short h; };
        printf("%d ", (int)sizeof(S));
    }
    S again = { 3, 4 };
    printf("%d %d %d %d %d\n", s.a, s.b, again.a + again.b, (int)sizeof(S), (int)sizeof(::S));
    return 0;
}
