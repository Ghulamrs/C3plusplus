// `auto` locals initialised from a scalar element `*p` or `p[i]` (std::sort's swap and pivot): typed as the element under
// each binding, so the bodies are made from the read.
#include <stdio.h>
#include <utility>

template <class It> void swapAt(It a, It b) {
    auto held = std::move(*a);
    *a = std::move(*b);
    *b = std::move(held);
}

template <class T> struct Less {
    bool operator()(const T &a, const T &b) const { return a < b; }
};

template <class It, class L> It lastBelow(It from, It to, L less) {
    auto pivot = from[0];
    It at = from;
    for (It i = from + 1; i != to; ++i)
        if (less(*i, pivot)) at = i;
    return at;
}

int main() {
    int a[4] = { 4, 1, 3, 2 };
    double d[3] = { 2.5, 0.5, 1.5 };
    const char *s[2] = { "left", "right" };
    swapAt(a, a + 3);
    swapAt(d, d + 1);
    swapAt(s, s + 1);
    printf("%d %d %g %g %s %s\n", a[0], a[3], d[0], d[1], s[0], s[1]);
    printf("%d %g\n", static_cast<int>(lastBelow(a, a + 4, Less<int>()) - a), *lastBelow(d, d + 3, Less<double>()));
    return 0;
}
