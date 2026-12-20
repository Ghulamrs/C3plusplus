#include <cstdio>
enum class E { a = 3, b = 5 };
int take(int x) { return x; }
template <class T> int k(T t, T u) { int arr[8] = {0}; return (t << 1) == 0 ? 1 : 2; }
int main() {
    printf("%d\n", k(E::a, E::b));
    return 0;
}
