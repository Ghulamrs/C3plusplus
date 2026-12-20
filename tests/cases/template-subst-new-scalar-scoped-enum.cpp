// `new T(args...)` of a scalar T from one value of a scoped enumeration is ill-formed, under a binding as outside one:
// the enumeration converts only with a cast ([dcl.enum]/10). A class T's constructor takes the values instead.
#include <cstdio>

enum class Op { Add, Mul = 7 };

template <class T, class... A> T *makeN(A... args) { return new T(args...); }

int main() {
    int *bad = makeN<int>(Op::Mul);
    std::printf("%d\n", *bad);
    return 0;
}
