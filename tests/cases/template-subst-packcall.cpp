#include <utility>
#include <cstdio>
int add(int a, int b) { return a + b; }
int neg(int a) { return -a; }
int zero() { return 0; }
template <class... A> int callAdd(A... a) { return add(a...); }
template <class... A> int twice(A... a) { return add(neg(a)...) * 2; }
template <class... A> int none(A... a) { return zero(a...); }
template <class... A> int fw(A &&... a) { return add(std::forward<A>(a)...); }
int main() {
    int x = 5;
    std::printf("%d %d %d %d\n", callAdd(3, 4), twice(1, 2), none(), fw(x, 6));
    return 0;
}
