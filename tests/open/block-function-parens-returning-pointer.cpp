// `int(*(f)(int));` in a block declares a function returning int *; refused, "expected ')'".
#include <cstdio>
int cell = 4;
int main() {
    int(*(f)(int));
    std::printf("%d\n", *f(1));
    return 0;
}
int *f(int k) { cell += k; return &cell; }
