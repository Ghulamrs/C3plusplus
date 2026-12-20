// R5: make_owned over a class pack - `new T(std::forward<A>(args)...)` of a class, its constructor chosen under the binding, held by unique_ptr
#include <memory>
#include <utility>
#include <cstdio>
template <class T, class... A>
std::unique_ptr<T> make_owned(A &&...args) { return std::unique_ptr<T>(new T(std::forward<A>(args)...)); }
struct P { int a, b; P(int x, int y) : a(x), b(y) {} };
struct Q { int v; explicit Q(int x) : v(x) {} };
int main() {
    int k = 4;
    std::unique_ptr<P> p = make_owned<P>(k, 5);
    std::unique_ptr<Q> q = make_owned<Q>(7);
    std::printf("%d %d %d\n", p->a, p->b, q->v);
    return 0;
}
