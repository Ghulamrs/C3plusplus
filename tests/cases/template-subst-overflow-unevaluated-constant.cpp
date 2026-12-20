#include <cstdio>
template <class T> struct Either { static const bool big = sizeof(T) > 4 || (2147483647 + 1 > 0); };
template <class T> struct Pick { static const int k = sizeof(T) > 4 ? 1 : 2147483647 + 1; };
template <class T> struct Named { enum { k = sizeof(T) > 4 || (2147483647 + 1 > 0) }; };
int main() { std::printf("%d %d %d\n", (int)Either<double>::big, Pick<double>::k, (int)Named<double>::k); }
