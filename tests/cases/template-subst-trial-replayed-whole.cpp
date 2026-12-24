// `new T(a)` of a class from a scoped enumeration: a constructor's value, no conversion to T, and made from the read under
// -templates=subst since cx-mend11. Until then its making raised that error and the file was compiled whole in the default mode.
#include <cstdio>

enum class Op { Add, Mul = 7 };

struct Step {
    int n;
    explicit Step(Op op) : n(static_cast<int>(op)) {}
};

template <class T, class A> T *make1(A a) { return new T(a); }

int main() {
    Step *q = make1<Step>(Op::Mul);
    std::printf("%d\n", q->n);
    delete q;
    return 0;
}
