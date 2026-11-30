// [temp.nondep]: a call with no dependent part is bound where the template is defined - a better match
// declared after the definition is not a candidate at the instantiation, whatever its arguments.
#include <cstdio>
namespace lib { struct Tag {}; int pick(Tag, double) { return 10; } }
int g(double) { return 1; }
template <class T> int use(T t) { return g(1) * 100 + pick(lib::Tag(), 2) + (int)t; }
template <class T> struct Box { int get() const { return g('a') + g(2); } };
int g(int) { return 2; }
int g(char) { return 3; }
namespace lib { int pick(Tag, int) { return 20; } }
int main() {
    Box<int> b;
    std::printf("%d %d %d\n", use(5), b.get(), g(1));
    return 0;
}
