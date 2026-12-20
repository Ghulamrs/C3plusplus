#include <cstdio>
int dtors = 0;
template <class T> struct Dtor { T a; ~Dtor() { dtors++; } };
struct Plain { ~Plain() { dtors += 10; } };
template <class T> void dt() { Dtor<T>(); }
int main() {
    dt<int>();
    Dtor<char>();
    Plain();
    printf("%d\n", dtors);
    return 0;
}
