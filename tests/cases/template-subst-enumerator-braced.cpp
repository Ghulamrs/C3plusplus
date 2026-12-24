// [dcl.init.list]/7: a braced scalar from a constant that waits for the binding - a local enumerator over sizeof(T), a value
// parameter - is read, and fitted under each binding.
extern "C" int printf(const char *, ...);
template <class T> int braced(T) { enum { E = sizeof(T) }; char c{E}; short s = { E + 1 }; return c * 10 + s; }
template <int N> int param() { char c{N}; unsigned u{N}; return c + static_cast<int>(u); }
int main() {
    printf("%d %d %d\n", braced('a'), braced(1), braced(1.5));
    printf("%d %d\n", param<3>(), param<100>());
    return 0;
}
