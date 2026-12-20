#include <cstdio>
template <class T> int first(T *base) { auto v = *base; v = base[1]; return v; }
template <class It> int second(It base) { auto v = *base; v = base[1]; return v; }
int main() {
    const int k[3] = {7, 8, 9};
    printf("%d %d %d\n", first<const int>(k), first(k), second(k));
    return 0;
}
