#include <cstdio>
#include <memory>
#include <vector>

struct Expr {
    int v;
    explicit Expr(int v) : v(v) {}
    int type() const { return v; }
};

template <class Args> static int argumentTypes(const Args &args) {
    int t = 0;
    for (std::size_t i = 0; i < args.size(); i++) t += args[i]->type();
    return t;
}

int main() {
    std::vector<std::unique_ptr<Expr> > args;
    args.push_back(std::unique_ptr<Expr>(new Expr(3)));
    args.push_back(std::unique_ptr<Expr>(new Expr(5)));
    std::printf("%d\n", argumentTypes(args));
    return 0;
}
