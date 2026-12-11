// R5: a member template's body naming `&M<F, R>::call`, a static member function of a class its own parameter makes, made from
// the read under the binding.
#include <cstdio>

template <class F, class R> struct M {
    static R call(int i) { return F::twice(i); }
};

struct Doubler { static int twice(int i) { return 2 * i; } };
struct Tripler { static int twice(int i) { return 3 * i; } };

template <class R> struct Fn {
    R (*call_)(int);
    template <class F> Fn(F) : call_(&M<F, R>::call) {}
    R operator()(int i) { return call_(i); }
};

int main() {
    Fn<int> a((Doubler()));
    Fn<int> b((Tripler()));
    std::printf("%d %d\n", a(2), b(4));
    return 0;
}
