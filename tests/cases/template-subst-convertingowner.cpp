#include <cstdio>
#include <memory>

struct B { virtual ~B() {} virtual int f() const { return 1; } };
struct D : B { int f() const { return 2; } };

int main() {
    std::unique_ptr<D> d(new D);
    std::unique_ptr<B> b(std::move(d));
    std::printf("%d %d\n", b->f(), d.get() == 0);
}
