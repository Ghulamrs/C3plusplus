// `new T(a)` over a type parameter, `a` a scoped enumeration under the binding: a class's constructor takes it, one of several
// chosen by its type, beside the enumeration itself and a scalar. The read marked an expanded pack's or a list's values alone as
// a constructor's, so `new T(a)` raised [dcl.enum]/10 and the unit was compiled whole again. .expected is clang's output.
extern "C" int printf(const char *, ...);
enum class Op { Add, Mul = 7 };
enum class Big : long long { One = 1, Far = 5000000000LL };
struct Step { int n; explicit Step(Op op) : n(static_cast<int>(op)) {} };
struct Two { int n; Two(Op a, int b) : n(static_cast<int>(a) + b) {} Two(int v) : n(v) {} };
struct Over { int n; Over(Op) : n(1) {} Over(int) : n(2) {} Over(Big) : n(3) {} ~Over() { printf("~%d\n", n); } };
template <class T, class A> T *make1(A a) { return new T(a); }
template <class T, class A> T *pack(A a) { T *p = new T(a, 3); return p; }
template <class T> T *copy(const T &a) { return new T(a); }
int main() {
    Step *q = make1<Step>(Op::Mul);
    Two *t = pack<Two>(Op::Mul), *u = make1<Two>(4);
    Over *o = make1<Over>(Op::Add), *i = make1<Over>(5), *b = make1<Over>(Big::Far);
    Op *e = make1<Op>(Op::Mul), *c = copy(Op::Mul);
    long *w = make1<long>(6);
    printf("%d %d %d %d %d %d %d %d %d\n", q->n, t->n, u->n, o->n, i->n, b->n, static_cast<int>(*e), static_cast<int>(*c), static_cast<int>(*w));
    delete q; delete t; delete u; delete o; delete i; delete b; delete e; delete c; delete w;
    return 0;
}
