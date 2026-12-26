// A class template's static data members named through the class as a call's arguments in a function template: `X::plain`, X a
// local typedef of the class over the function's own parameters, and `S<T, U>::plain` written whole - objects and constants.
extern "C" int printf(const char *, ...);

template <class T, unsigned U> struct Stock {
    enum { Count = 5, Over = U + 1 };
    static const int step = 3;
    static const unsigned char small = 200;
    static int plain;
    static T typed;
    static double ratio;
    static const char *label;
    static int list[3];
};
template <class T, unsigned U> int Stock<T, U>::plain = Count + U;
template <class T, unsigned U> T Stock<T, U>::typed = Count * 2;
template <class T, unsigned U> double Stock<T, U>::ratio = 3.5 + U;
template <class T, unsigned U> const char *Stock<T, U>::label = "stock";
template <class T, unsigned U> int Stock<T, U>::list[3] = { Count, Over, step };

int twice(int v) { return v * 2; }
double half(double v) { return v / 2; }

template <class T, unsigned U> void object() {
    typedef Stock<T, U> X;
    printf("%d\n", X::plain);
    printf("%d %g %s\n", X::plain, X::ratio, X::label);
}
template <class T, unsigned U> void whole() { printf("%d %g\n", Stock<T, U>::plain, Stock<T, U>::ratio); }
template <class T, unsigned U> void constant() {
    typedef Stock<T, U> X;
    printf("%d %d\n", X::step, X::small);
}
template <class T, unsigned U> void written() {
    typedef Stock<T, U> X;
    X::plain = X::plain + 1;
    printf("%d %d\n", X::plain, X::step);
}
template <class T, unsigned U> void converted() {
    typedef Stock<T, U> X;
    printf("%d %g\n", twice(X::plain), half(X::ratio));
}
template <class T, unsigned U> void cast() {
    typedef Stock<T, U> X;
    printf("%d\n", static_cast<int>(X::typed));
}
template <class T, unsigned U> void element() {
    typedef Stock<T, U> X;
    printf("%d %d %d\n", X::list[0], X::list[1], X::list[2]);
}
template <class T, unsigned U> void enumerator() {
    typedef Stock<T, U> X;
    printf("%d %d\n", X::Count, X::Over);
}

template <class T, unsigned U> void all() {
    object<T, U>();
    whole<T, U>();
    constant<T, U>();
    written<T, U>();
    converted<T, U>();
    cast<T, U>();
    element<T, U>();
    enumerator<T, U>();
}

int main() {
    all<int, 5u>();
    all<char, 2u>();
    all<double, 7u>();
    return 0;
}
