#include <cstdio>
enum class E { a = 3, b = 5 };
int take(int x) { return x; }
template <class T> int k(T t, T u) { int arr[8] = {0}; t += 1; return 1; }
int main() {
    printf("%d\n", k(E::a, E::b));
    return 0;
}
