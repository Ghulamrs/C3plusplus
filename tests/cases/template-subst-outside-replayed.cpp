// A body -templates=subst makes from its read and the lowering then refuses: `*++at` over a class's operators.
// The file is compiled again with that body replayed (Driver::compile), and the program is not refused.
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
