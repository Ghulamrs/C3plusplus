// A class template's own `static const int size = sizeof(T) * 2` in a template-id's list in its member's body - `Tag<size>::v`,
// `Flag<(size > 4)>::c`: the instance's value, never the one the definition was read with.
extern "C" int printf(const char *, ...);

template <int N> struct Tag { enum { v = N }; static const int twice = N * 2; };
template <bool B> struct Flag { static const int c = 1; };
template <> struct Flag<false> { static const int c = 0; };

template <class T> struct B {
    static const int size = sizeof(T) * 2;
    static const int more = size + 1;
    int tag() const { return Tag<size>::v; }
    int sum() const { return Tag<size + more>::v * 100 + Tag<more>::twice; }
    int flag() const { return Flag<(size > 4)>::c; }
};

template <class T> void all() {
    B<T> b;
    printf("%d %d %d\n", b.tag(), b.sum(), b.flag());
}

int main() {
    all<char>();
    all<short>();
    all<double>();
    return 0;
}
