// cx-m87x: a class template's constexpr member over its int parameters, made from its read. Each call's constant is the
// read's return folded over the call's frame: an array bound, a case label, a template argument and a static_assert.
// Another binding of the same members (short, unsigned, long long) is left to the replay, and run-time calls run.
#include <cstdio>

template <class T> struct Ops {
    static constexpr T add(T a, T b) { return a + b; }
    static constexpr int scale(T v) { return v * 3 - 1; }
    static constexpr int pick(int a, int unused, int b) { return a - b + unused * 0; }
    static constexpr int safe(int a, int b) { return b != 0 && a / b > 1; }
    static constexpr int either(int a, int b) { return a == 0 || 10 % a == b; }
    constexpr int member(int v) const { return v % 5; }
};
template <int N> struct Base {
    static constexpr int past(int v) { return v + N; }
    static constexpr int below(int v) { return -(v) < N; }
};
template <int N> struct Tag { enum { value = N }; };

static_assert(Ops<int>::scale(4) == 11, "scale");
static_assert(Base<7>::past(-2) == 5, "past");
static_assert(Base<7>::below(-6) == 1, "below");
static_assert(Ops<int>::safe(9, 0) == 0, "the right operand is not reached");
static_assert(Ops<int>::safe(9, 2) == 1, "safe");
static_assert(Ops<int>::either(0, 3) == 1, "either, the left alone");
static_assert(Ops<int>::either(4, 2) == 1, "either");
static_assert(Ops<short>::add(1, 2) == 3, "short");
static_assert(Ops<unsigned>::scale(2) == 5, "unsigned");
static_assert(Ops<long long>::add(1, 2) == 3, "long long");

int main() {
    int a[Ops<int>::add(2, 3)];
    int r = 7, n = 0;
    switch (r) {
    case Ops<int>::pick(9, 100, 2): n = 1; break;
    default: n = 2;
    }
    Ops<int> o;
    std::printf("%d %d %d\n", static_cast<int>(sizeof a / sizeof a[0]), n, static_cast<int>(Tag<Ops<int>::add(20, 22)>::value));
    std::printf("%d %d %d %d\n", o.member(r), Ops<int>::scale(r), Base<7>::past(r), Ops<int>::safe(r, 0));
    std::printf("%d %d\n", static_cast<int>(Ops<short>::add(4, 5)), static_cast<int>(Ops<long long>::add(r, 5)));
    return 0;
}
