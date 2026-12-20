#include <cstdio>
#include <utility>
enum class Op { Add, Mul = 7 };
struct Step { Op op; int n; Step(Op op, int n) : op(op), n(n) {} };
template <class T, class A, class B> T *make2(A a, B b) { return new T(a, b); }
template <class T, class... A> T *makeN(A... args) { return new T(args...); }
int main() {
    long *bad = makeN<long>(Op::Mul);
    Step *s = make2<Step>(Op::Add, 2);
    std::printf("%ld %d\n", *bad, s->n);
    return 0;
}
