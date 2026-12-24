// A template body's array of a bound the parameters give: bound by `const T (&)[N]`, cast to a pointer, and filled by rows of braces.
extern "C" int printf(const char *, ...);

template <class T, int N> int extent(const T (&)[N]) { return N; }
template <class T, int N> T last(const T (&a)[N]) { return a[N - 1]; }
template <int N> int chars() { char a[N + 1] = { 1 }; a[N] = 6; return extent(a) * 10 + last(a); }
template <class T> int typed() { const T a[sizeof(T) + 1] = { T(1), T(2) }; return extent(a) * 10 + static_cast<int>(a[1] + last(a)); }
template <int N> int rows() {
    int a[2][N] = { { 1 }, { N, 5 } };
    int b[][2] = { { N, 1 }, { 2 }, { N + 1 } };
    return a[1][0] * 1000 + a[1][1] * 100 + b[2][0] * 10 + static_cast<int>(sizeof b / sizeof b[0]);
}
template <class T> struct Slot {
    unsigned char room[sizeof(T) * 2];
    T *first() { return reinterpret_cast<T *>(room); }
    T *second() { return (T *)(room + sizeof(T)); }
    int apart() { return static_cast<int>(second() - first()); }
};

int main() {
    printf("%d %d\n", chars<2>(), chars<7>());
    printf("%d %d\n", typed<int>(), typed<char>());
    printf("%d %d\n", rows<2>(), rows<4>());
    union { Slot<int> s; long long aligned; } u;
    *u.s.first() = 41;
    printf("%d %d\n", *u.s.first(), u.s.apart());
    return 0;
}
