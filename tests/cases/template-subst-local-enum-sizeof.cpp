// cx-mend10: a local enumerator over sizeof(T) has its value under each binding, not the read's stand-in ([temp.dep.constexpr]/2).
extern "C" int printf(const char *, ...);
template <class T> int e1(T) { enum class S : short { L = sizeof(T) * 100 }; return static_cast<int>(S::L); }
template <class T> int e2(T) { enum U { A = sizeof(T), B }; return A * 10 + B; }
template <class T> int e3(T) { const int k = sizeof(T); enum class S : short { L = k, M }; return static_cast<int>(S::M); }
int main() {
    printf("%d %d %d\n", e1('a'), e1(1), e1(1.5));
    printf("%d %d %d\n", e2('a'), e2(1), e2(1.5));
    printf("%d %d %d\n", e3('a'), e3(1), e3(1.5));
    return 0;
}
