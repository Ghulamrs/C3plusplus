#include <cstdio>
struct S3 { short a, b, c; };
template <class T> struct Buf {
    T data[2];
    int n;
    Buf() : n(0) {}
};
int main() {
    Buf<S3> c;
    Buf<int> d;
    printf("%d %d %d\n", c.n, d.n, (int)sizeof(c.data));
    return 0;
}
