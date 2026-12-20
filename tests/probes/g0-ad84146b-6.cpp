#include <cstdio>
enum class E { a = 3, b = 5 };
template <class T> T pass(T t) { return t; }
template <class T> int k(T t) { return !pass(t) ? 1 : 2; }
template <class T> int m(T t) { do { return 1; } while (!t); }
int main() {
    printf("%d\n", k(E::a) + m(1));
    return 0;
}
