#include <cstdio>
struct S {
    template <class P, int N> int arr(const P (&a)[N]) const { return N; }
};
int main() {
    S s;
    int two[2];
    std::printf("%d\n", s.arr(two));
    return 0;
}
