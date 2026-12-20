#include <cstdio>
#include <memory>
#include <vector>
#include <map>
static int carrow, marrow;
struct Expr {
    int v;
    explicit Expr(int v) : v(v) {}
    virtual ~Expr() {}
    virtual int type() const { return v; }
    int add(int k, int j = 1) { v += k * j; return v; }
    Expr *self() { return this; }
};
struct Neg : Expr { explicit Neg(int v) : Expr(v) {} int type() const { return -v; } };
template <class T> struct Ptr {
    T *p;
    T *operator->() { marrow++; return p; }
    const T *operator->() const { carrow++; return p; }
};
template <class T> struct Outer { Ptr<T> in; Ptr<T> &operator->() { return in; } };
template <class Args> static int types(const Args &args) {
    int t = 0;
    for (std::size_t i = 0; i < args.size(); i++) t = t * 10 + args[i]->type() + args[i]->v;
    return t;
}
template <class Args> static int mut(Args &args) {
    int t = 0;
    for (std::size_t i = 0; i < args.size(); i++) { t += args[i]->add(2); t += args[i]->add(1, 3); t += args[i]->self()->v; args[i]->v++; }
    return t;
}
template <class M, class K> static int viaMap(M &m, const K &k) { return m[k]->type() * 2 + m[k]->v; }
template <class A> static int viaArr(A &a, const A &c) { return a[0]->v + a[1]->add(5) + c[0]->v + c[1]->type(); }
int main() {
    std::vector<std::unique_ptr<Expr> > args;
    args.push_back(std::unique_ptr<Expr>(new Expr(3)));
    args.push_back(std::unique_ptr<Expr>(new Neg(5)));
    int a = types(args), b = mut(args);
    Expr e1(1), e2(2);
    std::vector<Ptr<Expr> > ps(2); ps[0].p = &e1; ps[1].p = &e2;
    int c = types(ps), d = mut(ps);
    std::vector<Outer<Expr> > os(1); os[0].in.p = &e2;
    int f = mut(os);
    std::map<int, std::unique_ptr<Expr> > m;
    m[4] = std::unique_ptr<Expr>(new Neg(7));
    Ptr<Expr> arr[2] = { { &e1 }, { &e2 } };
    int g = viaMap(m, 4), h = viaArr(arr, arr);
    std::printf("%d %d %d %d %d %d %d c%d m%d\n", a, b, c, d, f, g, h, carrow, marrow);
    return 0;
}
