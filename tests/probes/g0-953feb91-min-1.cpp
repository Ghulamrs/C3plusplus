#include <cstdio>
struct Pick {
    int which;
    Pick(int x, bool b) : which(1) {}
};
template <class T> struct Holder {
    typedef Pick found;
    T a[2];
    found t() { return found(a[0], true); }
};
int main() {
    Holder<int> h = {{7, 8}};
    printf("%d\n", h.t().which);
    return 0;
}
