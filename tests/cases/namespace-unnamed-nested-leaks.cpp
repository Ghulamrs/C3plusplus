// An unnamed namespace inside `n` is n's by its using-directive, not the file's: the global `f` is a function of its
// own, though it is declared after the unnamed namespace.
#include <cstdio>
namespace n {
namespace {
int f(int a, int b) { return a + b; }
}
}
int f(int a, int b) { return a - b; }
int main() {
    std::printf("%d %d\n", f(9, 2), n::f(9, 2));
    return 0;
}
