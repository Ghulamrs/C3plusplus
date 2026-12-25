// A directive's names count as the nearest namespace holding both it and them, and only where it stands, [namespace.udir]/2.
extern "C" int printf(const char *, ...);
int one(int) { return 1; }
namespace lib { int pick(int) { return 7; } int one(int) { return 7; } int w = 7; struct T { static int id() { return 7; } }; }
using namespace lib;
namespace n {
int pick(int) { return 2; }
int w = 2;
namespace x { int f(int) { return 2; } struct Q { static int id() { return 2; } }; int z = 2; }
template <class A> int two(A) { return 2; }
namespace in {
using namespace lib;
int far() { return pick(0) * 10 + w; }
namespace { namespace x { int f(int) { return 3; } struct Q { static int id() { return 3; } }; int z = 3; } }
int nested() { return x::f(0) * 100 + x::Q::id() * 10 + x::z; }
int libOnly() { return lib::one(0) * 10 + T::id(); }
namespace { template <class A> int two(A *) { return 3; } int cnt(int a) { return a ? 1 + cnt(a - 1) : 3; } int cnt(double) { return 5; } }
int tw() { int a = 0; return two(&a) * 10 + cnt(2); }
int block() { using namespace x; return z * 10 + f(0); }
template <class A> struct Holder { A a; int get() { return cnt(a) * 10 + x::z; } };
template <class A> int through(A a) { return cnt(a) + x::f(0); }
}
}
int main() {
    printf("%d %d %d %d %d\n", n::in::far(), n::in::nested(), n::in::libOnly(), n::in::tw(), n::in::block());
    n::in::Holder<int> h; h.a = 1;
    n::in::Holder<double> k; k.a = 1;
    printf("%d %d %d %d\n", h.get(), k.get(), n::in::through(1), n::in::through(1.0));
    return 0;
}
