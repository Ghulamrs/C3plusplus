#include <cstdio>
struct C { int bias; template <class T> operator T() const; };
template <class T> C::operator T() const { return (T)bias * 3; }
int main() { C c; c.bias = 4; long long l = c; std::printf("%lld\n", l); return 0; }
