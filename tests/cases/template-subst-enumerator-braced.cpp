// [dcl.init.list]/7: a braced scalar from a constant that waits for the binding - a local enumerator over sizeof(T), a value
// parameter, a dependent sizeof - is read, and fitted under each binding.
extern "C" int printf(const char *, ...);
template <class T> int braced(T) { enum { E = sizeof(T) }; char c{E}; short s = { E + 1 }; return c * 10 + s; }
template <class T> struct M { int h() { enum { E = sizeof(T) }; unsigned char u{E}; return u; } };
template <int N> int param() { char c{N}; unsigned u{N}; return c + static_cast<int>(u); }
template <class T> int sized() { short s{sizeof(T)}; return s; }
int main() {
    printf("%d %d %d\n", braced('a'), braced(1), braced(1.5));
    M<char> x; M<int> y;
    printf("%d %d\n", x.h(), y.h());
    printf("%d %d %d %d\n", param<3>(), param<100>(), sized<char>(), sized<double>());
    return 0;
}
