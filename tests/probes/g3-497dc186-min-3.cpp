#include <cstdio>
struct B { int b; };
struct D : B { int d; };
template <class T> int downRef(T &r) { return static_cast<D &>(r).d; }
int main() {
    D d; d.b = 3; d.d = 4; B &br = d;
    std::printf("%d\n", downRef(br));
    return 0;
}
