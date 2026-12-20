#include <cstdio>
#include <memory>
#include <utility>
template <class T, class... A> std::unique_ptr<T> make_owned(A &&...args) { return std::unique_ptr<T>(new T(std::forward<A>(args)...)); }
struct Expr {
    virtual ~Expr() {}
    virtual int value() const = 0;
};
typedef std::unique_ptr<Expr> ExprPtr;
enum class Op { Add, Mul };
struct Num : Expr {
    int n;
    explicit Num(int n) : n(n) {}
    int value() const { return n; }
};
struct Binary : Expr {
    Op op;
    ExprPtr l, r;
    Binary(Op op, ExprPtr l, ExprPtr r) : op(op), l(std::move(l)), r(std::move(r)) {}
    int value() const { return op == Op::Add ? l->value() + r->value() : l->value() * r->value(); }
};
int main() {
    ExprPtr a = make_owned<Num>(4), b = make_owned<Num>(5);
    ExprPtr c = make_owned<Binary>(Op::Mul, std::move(a), std::move(b));
    std::printf("%d\n", c->value());
}
