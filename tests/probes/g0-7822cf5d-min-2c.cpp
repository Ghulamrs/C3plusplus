#include <cstdio>
struct S3 { short a, b, c; };
struct Buf {
    S3 data[2];
    int n;
    Buf() : n(0) {}
};
int main() {
    Buf c;
    printf("%d %d\n", c.n, (int)sizeof(c.data));
    return 0;
}
