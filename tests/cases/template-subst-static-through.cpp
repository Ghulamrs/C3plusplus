// A static local of a template's body whose value waits for the binding: over a parameter, and by a local constant that is.
extern "C" int printf(const char *, ...);

template <int N> int counted() {
    static int s = N * 2;
    static const int t = N + 1;
    return s += t;
}
template <int N> int through() {
    const int k = N + 1;
    static int s = k * 2;
    static const int t = k;
    return s += t;
}
template <class T> int sized() {
    const int k = sizeof(T);
    static int s = k;
    static const unsigned u(sizeof(T) * 2);
    return s += static_cast<int>(u);
}

int main() {
    const int a = counted<3>(), b = counted<3>(), c = counted<9>();
    printf("%d %d %d\n", a, b, c);
    const int d = through<3>(), e = through<3>(), f = through<9>();
    printf("%d %d %d\n", d, e, f);
    const int g = sized<char>(), h = sized<int>(), i = sized<int>();
    printf("%d %d %d\n", g, h, i);
    return 0;
}
