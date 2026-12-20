#include <cstdio>
struct It {
    int *p;
    int &operator*() const { return *p; }
    It &operator++() { ++p; return *this; }
};
template <class I> int rd(I at) { int a = *++at; return a; }
int main() {
    int b[] = { 4, 5, 6, 7 };
    It bt = { b };
    std::printf("%d\n", rd(bt));
    return 0;
}
