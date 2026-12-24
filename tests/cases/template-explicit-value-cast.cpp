// `f<int, static_cast<int>(sizeof(T))>(2)`: the cast's own `>` closes the cast, once read as `f<...>(sizeof(T)) > (2)`.
extern "C" int printf(const char *, ...);

template <class T, int N> T fill(T t) {
    T s = 0;
    for (int i = 0; i < N; i++) s = static_cast<T>(s + t);
    return s;
}
template <class T> int sized(T) { return fill<int, static_cast<int>(sizeof(T))>(2); }

int main() {
    printf("%d %d %d\n", sized('a'), sized(3), sized(2.5));
    printf("%d\n", fill<int, static_cast<int>(3)>(5));
    return 0;
}
