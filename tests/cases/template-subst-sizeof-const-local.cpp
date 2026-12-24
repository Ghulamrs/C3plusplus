// cx-m87ao: `sizeof(Buf<k>)`, k a const int local made from `sizeof(T)`: the size under each binding, which the typed
// check holds to k's own value (Typer::boundWorth, through the conversion to int the local makes).
extern "C" int printf(const char *, ...);
template <int N> struct Buf { char b[N + 1]; };
template <class T> int sized(T) { const int k = sizeof(T); return static_cast<int>(sizeof(Buf<k>)); }
template <class T> int chained(T) {
    const int k = sizeof(T) * 2;
    const int m = k + 1;
    return static_cast<int>(sizeof(Buf<m - 1>)) * 100 + static_cast<int>(sizeof(Buf<k + m>));
}
template <class T> int narrowed(T) { const int k = sizeof(T) - 1; return static_cast<int>(sizeof(Buf<k * 2>)); }
int main() {
    printf("%d %d %d\n", sized('a'), sized(1), sized(1.5));
    printf("%d %d %d\n", chained('a'), chained(1), chained(1.5));
    printf("%d %d %d\n", narrowed('a'), narrowed(1), narrowed(1.5));
    return 0;
}
