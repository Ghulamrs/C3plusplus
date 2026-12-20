#include <cstdio>
struct It {
    int *p;
    int &operator*() const { return *p; }
    It &operator++() { ++p; return *this; }
    It operator++(int) { It t = *this; ++p; return t; }
    It &operator--() { --p; return *this; }
};
template <class I> int post(I at) { int b = *at++; return b; }
template <class I> int pred(I at) { int c = *--at; return c; }
int main() {
    int b[] = { 4, 5, 6, 7 };
    It bt = { b + 1 };
    std::printf("%d %d\n", post(bt), pred(bt));
    return 0;
}
