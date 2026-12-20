#include <cstdio>
enum class E { a = 3, b = 5 };
template <class T> int k(T t, T u) { (void)(t < 4); (void)(t + u); return 1; }
int main() {
    printf("%d\n", k(E::a, E::b));
    return 0;
}
