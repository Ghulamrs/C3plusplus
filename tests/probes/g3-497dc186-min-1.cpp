#include <cstdio>
struct B { int b; };
struct D : B { int d; };
template <class T> int down(T *p) { return static_cast<D *>(p)->d; }
int main() {
    D d; d.b = 3; d.d = 4; B *bp = &d;
    std::printf("%d\n", down(bp));
    return 0;
}
