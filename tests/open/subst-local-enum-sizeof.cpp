// Wrong under -templates=subst alone (the replay answers as clang; main 4faf4b91 too): an enumerator of a local enumeration made
// from sizeof(T) keeps the read's stand-in value, 0, in a body made from the read. Run with CXX1="./cxx3.exe -templates=subst". cx-rvT.
extern "C" int printf(const char *, ...);
template <class T> int e1(T) { enum class S : short { L = sizeof(T) * 100 }; return static_cast<int>(S::L); }
template <class T> int e2(T) { enum U { A = sizeof(T), B }; return A * 10 + B; }
int main() {
    printf("%d %d %d\n", e1('a'), e1(1), e1(1.5));
    printf("%d %d %d\n", e2('a'), e2(1), e2(1.5));
    return 0;
}
