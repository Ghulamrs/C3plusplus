#include <cstdio>
struct O { template <class T> int sz(const T &t) const; };
template <class T> int O::sz(const T &t) const { return (int)sizeof(T); }
template <> int O::sz<int>(const int &t) const { return -t; }
int main() { O o; std::printf("%d %d\n", o.sz('a'), o.sz(42)); return 0; }
