#include <cstdio>
#include <memory>
#include <vector>
#include <string>
struct Expr {
    int v; std::string nm;
    std::vector<std::unique_ptr<Expr> > kids;
    explicit Expr(int v) : v(v), nm("e") {}
    int type() const { return v; }
    int scaled(int k) const { return v * k; }
    long scaled(long k) const { return v * k + 1; }
    const std::string &name() const { return nm; }
    void bump() { v++; }
};
template <class Args> static int types(const Args &args) { int t = 0; for (std::size_t i = 0; i < args.size(); i++) t += args[i]->type(); return t; }
template <class Args, class K> static long scaled(const Args &args, K k) { long t = 0; for (std::size_t i = 0; i < args.size(); i++) t += args[i]->scaled(k) + args[i]->v; return t; }
template <class Args> static int names(const Args &args) { int t = 0; for (std::size_t i = 0; i < args.size(); i++) t += (int)args[i]->name().size() + (int)args[i]->nm.size(); return t; }
template <class Args> static int deep(const Args &args) { int t = 0; for (std::size_t i = 0; i < args.size(); i++) for (std::size_t j = 0; j < args[i]->kids.size(); j++) t += args[i]->kids[j]->type(); return t; }
template <class Args> static void bump(Args &args) { for (std::size_t i = 0; i < args.size(); i++) { args[i]->bump(); args[i]->v += 10; } }
template <class Args> static int ends(const Args &args) { return args[0]->type() * 100 + args[args.size() - 1]->type() + (*args[0]).v + args[0].get()->v; }
int main() {
    std::vector<std::unique_ptr<Expr> > args;
    args.push_back(std::unique_ptr<Expr>(new Expr(3)));
    args.push_back(std::unique_ptr<Expr>(new Expr(5)));
    args[0]->kids.push_back(std::unique_ptr<Expr>(new Expr(40)));
    args[1]->kids.push_back(std::unique_ptr<Expr>(new Expr(2)));
    int a = types(args);
    long b = scaled(args, 2), c = scaled(args, 3L);
    bump(args);
    std::printf("%d %ld %ld %d %d %d %d\n", a, b, c, names(args), deep(args), types(args), ends(args));
    return 0;
}
