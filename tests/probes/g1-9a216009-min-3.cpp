#include <cstdio>
static int twice(int i) { return i * 2; }
struct Holder { int (&fr)(int); Holder(int (*f)(int)) : fr(*f) {} };
int main() {
    Holder h(twice);
    std::printf("%d\n", h.fr(4));
    return 0;
}
