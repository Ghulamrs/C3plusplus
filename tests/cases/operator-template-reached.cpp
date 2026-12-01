// [over.match.oper]/3: a non-member operator template is a candidate where unqualified lookup reaches it - the
// enclosing namespace, a using-directive's - or the operands' associated namespaces do.
extern "C" int printf(const char *, ...);

namespace N { struct S {}; template <class T> int operator+(const T &, const T &) { return 1; } }
namespace N { namespace R { template <class T> int operator-(const T &, const T &) { return 2; } } }
namespace P { template <class T> int operator/(const T &, const T &) { return 4; } }
namespace Q {
template <class T> int operator%(const T &, const T &) { return 5; }
int rem(const N::S &a, const N::S &b) { return a % b; }
}
using namespace N::R;

int main() {
    N::S a, b;
    using namespace P;
    printf("%d %d %d %d\n", a + b, a - b, a / b, Q::rem(a, b));
    return 0;
}
