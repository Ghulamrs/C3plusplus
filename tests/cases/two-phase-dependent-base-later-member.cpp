// beside cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p144/p144neg/tln1_dependent_base_member.cpp`, the accepted side:
// a member declared after the inline body that names it is found (the class is complete there), and `this->m` reaches the base's.
#include <cstdio>
template <class T> struct B { int m; B(); };
template <class T> B<T>::B() : m(4) {}
template <class T> struct D : B<T> { int f() { return later + this->m + B<T>::m; } int later; D(); };
template <class T> D<T>::D() : later(3) {}
int main() {
    D<int> d;
    std::printf("%d\n", d.f());
    return 0;
}
