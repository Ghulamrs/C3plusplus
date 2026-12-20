#include <cstdio>
enum class E { a = 3, b = 5 };
template <class T> int k(T t, T u) { T v = t; v = 3 == v ? u : t; return 1; }
int main() {
    printf("%d\n", k(E::a, E::b));
    return 0;
}
