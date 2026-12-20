#include <cstdio>
template <class P, int N> int arr(const P (&a)[N]) { return N; }
int main() {
    int two[2];
    std::printf("%d\n", arr(two));
    return 0;
}
