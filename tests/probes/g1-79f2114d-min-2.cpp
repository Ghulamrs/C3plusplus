#include <cstdio>
enum class Op { Add, Mul = 7 };
template <class T, class... A> T *makeN(A... args) { return new T(args...); }
int main() {
    int *bad = makeN<int>(Op::Mul);
    std::printf("%d\n", *bad);
    return 0;
}
