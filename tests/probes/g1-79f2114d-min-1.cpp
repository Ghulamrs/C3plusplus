#include <cstdio>
enum class Op { Add, Mul = 7 };
struct Step { int n; explicit Step(Op op) : n(static_cast<int>(op)) {} };
template <class T, class A> T *make1(A a) { return new T(a); }
int main() {
    Step *q = make1<Step>(Op::Mul);
    std::printf("%d\n", q->n);
    delete q;
    return 0;
}
