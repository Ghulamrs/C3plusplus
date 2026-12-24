// `*++at` over a class's operators, the inner one's result the outer one's object: made from its read under -templates=subst
// since cx-mend11. Until then the lowering refused the made body and Driver::compile replayed it, which this case held.
#include <cstdio>

struct It {
    int *p;
    int &operator*() const { return *p; }
    It &operator++() { ++p; return *this; }
};

template <class I> int second(I at) {
    int a = *++at;
    return a;
}

int main() {
    int b[] = { 4, 5, 6, 7 };
    It bt = { b };
    std::printf("%d\n", second(bt));
    return 0;
}
