// `int (Sel<1>::*r)`: a pointer to member whose class is a template-id; refused, "expected a member name".
#include <cstdio>
template <int M> struct Sel { int m; };
int main() {
    int (Sel<1>::*r) = &Sel<1>::m;
    Sel<1> s;
    s.m = 5;
    std::printf("%d\n", s.*r);
    return 0;
}
