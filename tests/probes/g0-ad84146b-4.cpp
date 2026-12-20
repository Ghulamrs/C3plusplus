#include <cstdio>
enum class E { a = 3, b = 5 };
template <class T> int k(T t, T u) { return (t && true) ? 1 : 2; }
int main() {
    printf("%d\n", k(E::a, E::b));
    return 0;
}
