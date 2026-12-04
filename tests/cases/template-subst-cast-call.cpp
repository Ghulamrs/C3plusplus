// R5-h step 30: `(T *)f(n)` in a class template's members, f's call dependent (`std::malloc(want * sizeof(T))`, a function
// template's): the cast is asked again once the walk and requestAll chose f (castsAfter), as <vector>'s grow and <string>'s.
#include <cstdio>
#include <cstdlib>

template <class U> void *carve(U n) { return std::malloc(sizeof(U) * (static_cast<unsigned>(n) + 1)); }

template <class T> struct Buf {
    T *items_;
    unsigned size_;
    void grow(unsigned want) {
        T *fresh = (T *)std::malloc(want * sizeof(T));
        for (unsigned i = 0; i < want; i++) fresh[i] = T(i + 1);
        items_ = fresh;
        size_ = want;
    }
    T *slot(T n) { T *p = static_cast<T *>(carve(n)); p[0] = n; return p; }
    const char *bytes() const { return (const char *)(items_); }
    void done() { std::free(items_); }
};

int main() {
    Buf<int> bi;
    bi.grow(3);
    printf("%d %d %d %u\n", bi.items_[0], bi.items_[1], bi.items_[2], bi.size_);
    int *s = bi.slot(4);
    printf("%d\n", *s);
    std::free(s);
    printf("%d\n", bi.bytes() == (const char *)bi.items_);
    bi.done();
    Buf<double> bd;
    bd.grow(2);
    printf("%.1f %.1f\n", bd.items_[0], bd.items_[1]);
    double *t = bd.slot(2.5);
    printf("%.1f\n", *t);
    std::free(t);
    bd.done();
    return 0;
}
