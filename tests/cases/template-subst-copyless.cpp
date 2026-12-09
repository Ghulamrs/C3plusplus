// m8r5e51: a comparator class by value passed on to a deduced call - algorithm's `Less less` - copied by its bytes,
// made from the typed tree; an empty class and one holding a scalar.
#include <cstdio>

struct Less {
    bool operator()(int a, int b) const { return a < b; }
};
struct Away {
    int from;
    bool operator()(int a, int b) const { return (a > from ? a - from : from - a) < (b > from ? b - from : from - b); }
};

template <class It, class L> It best(It from, It to, L less) {
    It b = from;
    for (It i = from; i != to; ++i)
        if (less(*i, *b)) b = i;
    return b;
}
template <class It, class L> void order(It from, It to, L less) {
    for (; from != to; ++from) {
        It b = best(from, to, less);
        int held = *from;
        *from = *b;
        *b = held;
    }
}
template <class It, class L> int first(It from, It to, L less) {
    order(from, to, less);
    return *from;
}

int main() {
    int a[6] = {5, 3, 9, 1, 7, 4};
    Less l;
    Away w;
    w.from = 6;
    std::printf("%d", first(a, a + 6, l));
    for (int i = 0; i < 6; i++) std::printf(" %d", a[i]);
    std::printf("\n%d", first(a, a + 6, w));
    for (int i = 0; i < 6; i++) std::printf(" %d", a[i]);
    std::printf("\n");
    return 0;
}
