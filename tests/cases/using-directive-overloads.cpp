// The namespaces a directive opens join the overload set of their level, and end with the namespace the directive stands in.
extern "C" int printf(const char *, ...);
int q() { return 1; }
int g = 1;
namespace n {
int pick(int) { return 2; }
namespace y { int pick(int) { return 7; } int q() { return 7; } int g = 7; }
namespace in { using namespace y; int h() { return q() * 10 + g; } }
int f() { return pick(0) * 100 + q() * 10 + g; }
namespace z { int f() { return pick(0) * 100 + q() * 10 + g; } }
namespace w {
int pick(int, int) { return 4; }
int pick(double) { return 4; }
namespace { int pick(int) { return 5; } int only(int a) { return pick(a) * 10 + pick(1.5 > 1 ? a : 0); } }
int f() { return pick(1) * 100 + pick(1.5) * 10 + pick(1, 2); }
}
namespace w { int again() { return pick(1) * 10 + only(1); } }
}
namespace { namespace top { int t() { return 6; } } }
using namespace top;
namespace m {
namespace in {
int pick(int) { return 3; }
namespace x { int pick(double) { return 4; } }
using namespace x;
int f() { return pick(0) * 10 + pick(1.5); }
}
}
int main() {
    printf("%d\n", m::in::f());
    printf("%d %d %d\n", n::in::h(), n::f(), n::z::f());
    printf("%d %d %d\n", n::w::f(), n::w::again(), t());
    return 0;
}
