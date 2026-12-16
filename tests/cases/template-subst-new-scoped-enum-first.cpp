#include <cstdio>
#include <memory>
#include <utility>
template <class T, class... A> std::unique_ptr<T> make_owned(A &&...args) { return std::unique_ptr<T>(new T(std::forward<A>(args)...)); }
enum class Op { Add, Mul };
struct Step {
    Op op;
    int n;
    Step(Op op, int n) : op(op), n(n) {}
    int apply(int x) const { return op == Op::Add ? x + n : x * n; }
};
int main() {
    std::unique_ptr<Step> a = make_owned<Step>(Op::Mul, 3), b = make_owned<Step>(Op::Add, 4);
    std::printf("%d\n", b->apply(a->apply(5)));
}
