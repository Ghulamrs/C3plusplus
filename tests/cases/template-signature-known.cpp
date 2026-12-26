// cx-m87cb: a specialization asked for again is found by its template and its arguments. Two templates of one name and one list
// are two functions, and so are one list's in two namespaces: neither may answer for the other.
extern "C" int printf(const char *, ...);

template <class T> struct Box {
    T held;
    explicit Box(T v) : held(v) {}
};
template <class U, class T> int width(const Box<T> &b, U extra) { return static_cast<int>(sizeof(b.held)) * 10 + static_cast<int>(sizeof(extra)); }
template <class U, class T> int width(const Box<T> *b, U extra) { return width<U, T>(*b, extra) + 100; }

template <class T> T twice(T v) { return v + v; }
template <class T> int pick(T, int) { return 1; }
template <class T> int pick(T, const char *) { return 2; }
template <int N, class T> T scaled(T v) { return static_cast<T>(v * N); }
template <class T, class... Rest> int count(T, Rest...) { return 1 + static_cast<int>(sizeof...(Rest)); }
template <class T> const char *kind(T) { return "value"; }
template <class T> const char *kind(T *) { return "pointer"; }

namespace far_away {
template <class T> T twice(T v) { return v * 20; }
}

template <class T> int both(T v) { return twice<int>(static_cast<int>(v)) + twice<T>(v); }

int main() {
    Box<char> c('a');
    Box<int> i(7);
    printf("%d %d %d %d\n", width<char>(c, 'x'), width<char>(i, 'x'), width<char>(&c, 'y'), width<char, int>(&i, 'y'));
    printf("%d %d %d\n", twice<int>(4), twice<int>(5), twice(6));
    printf("%d %d\n", far_away::twice<int>(4), far_away::twice<int>(5));
    printf("%d %d %d %d\n", pick<int>(1, 2), pick<int>(1, "s"), pick<int>(3, 4), pick<int>(3, "t"));
    printf("%d %d %d\n", scaled<3>(5), scaled<4>(5), scaled<3>(6));
    printf("%d %d %d\n", count<int, char, char>(1, 'a', 'b'), count<int, char>(1, 'a'), count<int, char, char>(2, 'c', 'd'));
    int at = 3;
    printf("%s %s %s\n", kind<int>(at), kind<int>(&at), kind<int>(4));
    printf("%d %d\n", both<int>(2), both<short>(3));
    return 0;
}
