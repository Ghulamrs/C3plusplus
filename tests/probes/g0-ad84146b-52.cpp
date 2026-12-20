#include <cstdio>
enum class E { a = 3, b = 5 };
template <class T> int k(T t, T u) { if (false) return t == 3; return 1; }
int main() {
    printf("%d\n", k(E::a, E::b));
    return 0;
}
