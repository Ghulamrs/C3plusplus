#include <cstdio>
#include <memory>
struct Pass { virtual ~Pass() {} virtual int run() const { return 1; } };
struct Two : Pass { int run() const { return 2; } };
struct Group { int sum; Group() : sum(0) {} void add(std::unique_ptr<Pass> p) { sum += p->run(); } };
template <class T> int fill(T k) {
    Group g;
    g.add(std::unique_ptr<Pass>(new Two()));
    g.add(std::unique_ptr<Pass>(new Pass()));
    return g.sum + static_cast<int>(k);
}
int main() { std::printf("%d\n", fill(4L)); }
