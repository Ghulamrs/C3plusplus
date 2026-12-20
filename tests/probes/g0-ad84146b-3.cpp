#include <cstdio>
enum class E { a = 3, b = 5 };
struct H { E e; };
template <class T> int k(const T &t) { return !t.e ? 1 : 2; }
int main() {
    H h = {E::a};
    printf("%d\n", k(h));
    return 0;
}
