#include <cstdio>
enum class E { a = 3, b = 5 };
template <class T> int k(T t, T u) { return (int)sizeof(t == 3); }
int main() {
    printf("%d\n", k(E::a, E::b));
    return 0;
}
