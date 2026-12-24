// M8.6 round 51: a comma expression passed to a dependent-name call. [expr.comma]/1: built in over a left operand
// that is no class or enumeration, its type and value category the right operand's - asked once, of the typed tree.
#include <cstdio>
int g(int v) { return v + 1; }
int g(double v) { return static_cast<int>(v) + 20; }
int g(char v) { return v + 300; }
template <class T> int last(T x, int k) { return g((x += 1, k)); }
template <class T> int first(T x, int k) { return g((k += 1, x)); }
template <class T> int both(T x, int k) { return g(((x += 2, k), x + 1)); }
int main() {
    std::printf("%d %d\n", last(1, 2), last(2.5, 4));
    std::printf("%d %d\n", first('a', 2), first(2.5, 4));
    std::printf("%d %d\n", both(3, 2), both('b', 4));
    return 0;
}
