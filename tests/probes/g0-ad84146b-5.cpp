#include <cstdio>
enum class E { a = 3, b = 5 };
template <class T> struct S {
    T v[2];
    int count() const { int n = 0; for (int i = 0; !v[i] && i < 2; i++) n++; return n; }
};
int main() {
    S<E> s = {{E::a, E::b}};
    printf("%d\n", s.count());
    return 0;
}
