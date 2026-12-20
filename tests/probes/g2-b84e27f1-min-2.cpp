#include <cstdio>
#include <functional>
template <class I> bool less(I a, I b) { return *a < *b; }
int main() {
    int a[2] = { 1, 2 };
    std::printf("%d\n", less(a, a + 1));
    return 0;
}
