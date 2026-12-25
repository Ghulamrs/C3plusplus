// std::printf over arguments of the bound types: an int, a char, a short, a float, a double, a pointer, a member call's result and an array.
#include <cstdio>

namespace report {
int tally(const char *what, ...);
int tally(const char *what, ...) { return what[0]; }
}

template <class T>
struct Span {
    T from, to;
    T length() const { return to - from; }
};

template <class T, int N>
void row(const char *name, const T (&v)[N], const char *each) {
    std::printf("%s (%d):", name, N);
    for (int i = 0; i < N; ++i) {
        std::printf(" ");
        std::printf(each, v[i]);
    }
    std::printf("\n");
}

template <class T>
void show(const char *name, const Span<T> &s, const char *each) {
    char word[] = "len";
    std::printf("%s %s ", name, word);
    std::printf(each, s.length());
    std::printf(" big %d, tally %d\n", s.length() > T(2) ? 1 : 0, report::tally("a", s.from, s.to));
}

template <class T>
void where(T *p, T *q) { std::printf("same %d, %s\n", p == q ? 1 : 0, static_cast<void *>(p) == static_cast<void *>(q) ? "here" : "apart"); }

int main() {
    const int ints[] = { 3, -4, 5 };
    const char chars[] = { 'x', 'y' };
    const short shorts[] = { -7, 8 };
    const float floats[] = { 1.5f, 2.25f };
    const double doubles[] = { 0.5, -8.125 };
    const char *const words[] = { "one", "two" };
    row("ints", ints, "%d");
    row("chars", chars, "%c");
    row("shorts", shorts, "%d");
    row("floats", floats, "%.2f");
    row("doubles", doubles, "%.3f");
    row("words", words, "%s");
    Span<int> a = { 2, 9 };
    Span<float> f = { 0.25f, 1.5f };
    show("int", a, "%d");
    show("float", f, "%.2f");
    int x = 0, y = 0;
    where(&x, &x);
    where(&x, &y);
    return 0;
}
