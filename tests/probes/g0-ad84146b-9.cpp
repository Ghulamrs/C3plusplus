#include <cstdio>
enum class E { a = 3, b = 5 };
template <class T> int k(T t) { return -t == 0 ? 1 : +t; }
int main() {
    printf("%d\n", k(E::a));
    return 0;
}
