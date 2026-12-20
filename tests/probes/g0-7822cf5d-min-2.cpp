#include <cstdio>
struct S3 { short a, b, c; };
template <class T, int N> struct Buf {
    static const int cap = N * 2;
    T data[cap];
    int n;
    Buf() : n(0) {}
};
int main() {
    Buf<S3, 1> c;
    printf("%d %d\n", c.n, (int)sizeof(c.data));
    return 0;
}
