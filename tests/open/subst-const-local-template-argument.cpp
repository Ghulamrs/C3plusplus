// Wrong under -templates=subst alone (the replay answers as clang; main 4faf4b91 too): a const local made from sizeof(T) keeps
// the read's stand-in value, 0, as a template argument in a body made from the read. Run with CXX1="./cxx3.exe -templates=subst". cx-rvT.
extern "C" int printf(const char *, ...);
template <int N> struct Tag { enum { v = N * 2 }; };
template <class T> int c6(T) { const int k = sizeof(T); return Tag<k>::v + k; }
int main() {
    printf("%d %d %d\n", c6('a'), c6(1), c6(1.5));
    return 0;
}
