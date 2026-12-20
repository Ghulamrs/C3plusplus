// A call through a pointer to function under a binding whose reference parameter needs a temporary of another type: a
// forwarded string literal to a `const Name &`. The temporary is the replay's to make; the program is not refused.
#include <cstdio>
#include <utility>

struct Name {
    int length;
    Name(const char *s) : length(0) { while (s[length] != 0) length++; }
};

template <class F, class A> static int call(F f, A &&a) { return f(std::forward<A>(a)); }

static int byName(const Name &n) { return n.length; }
static int byInt(const int &n) { return n + 1; }

int main() {
    int six = 6;
    std::printf("%d %d\n", call(byName, "four"), call(byInt, six));
    return 0;
}
