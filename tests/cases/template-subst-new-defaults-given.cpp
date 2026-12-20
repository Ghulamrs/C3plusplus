#include <cstdio>
#include <memory>
#include <utility>

template <class T, class... A> std::unique_ptr<T> make_owned(A &&... args) { return std::unique_ptr<T>(new T(std::forward<A>(args)...)); }

struct Span {
    Span(int a, long b = 2, int c = -1) : a_(a), b_(b), c_(c) {}
    int a_;
    long b_;
    int c_;
};

int main() {
    std::unique_ptr<Span> s = make_owned<Span>(1, 30L, 4);
    std::printf("%d %ld %d\n", s->a_, s->b_, s->c_);
    return 0;
}
