#include <cstdio>
enum class E { a = 3, b = 5 };
template <class T> struct W {
    T t;
    template <class U> int both(U u) const { return !u ? 1 : 0; }
};
int main() {
    W<int> w = {1};
    printf("%d\n", w.both(E::a));
    return 0;
}
