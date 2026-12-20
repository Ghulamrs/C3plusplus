#include <cstdio>
template <class T> struct Ring {
    T *base;
    int first() { auto v = *base; v = base[1]; return v; }
};
int main() {
    const int k[3] = {7, 8, 9};
    Ring<const int> rk = {k};
    printf("%d\n", rk.first());
    return 0;
}
