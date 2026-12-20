#include <cstdio>
struct It {
    int *p;
    int &operator*() const { return *p; }
    It &operator++() { ++p; return *this; }
};
template <class I> int rd(I at) { return *++at; }
template <class I> int rd2(I at) { ++at; int a = *at; return a; }
int main() {
    int b[] = { 4, 5, 6, 7 };
    It bt = { b };
    std::printf("%d %d\n", rd(bt), rd2(bt));
    return 0;
}
