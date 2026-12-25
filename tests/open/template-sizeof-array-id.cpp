// Open: refused in both modes ("'T' was not declared", line 5) since ca0df2c8 took back the mend that made it; cx-m87ap.
// `sizeof` of an array type-id in a body, its bound an expression over the parameters, a const local or an enumerator.
extern "C" int printf(const char *, ...);
template <int N> int value() { return static_cast<int>(sizeof(char[N + 2]) + sizeof(short[N])); }
template <class T> int size() { return static_cast<int>(sizeof(T[sizeof(T) + 1]) * 100 + sizeof(char[sizeof(T) * 2])); }
template <class T> int named() { enum { E = sizeof(T) }; const int k = sizeof(T) + 3; return static_cast<int>(sizeof(char[E + 2]) * 100 + sizeof(int[k])); }
template <int N> int rows() { return static_cast<int>(sizeof(int[N + 1][3]) * 10 + sizeof(char[2][N])); }
template <class T, int N> struct H { enum { k = N * 2 }; int in() const { return static_cast<int>(sizeof(T[k + 1])); } };
int main() {
    H<char, 2> a; H<int, 3> b;
    printf("%d %d %d %d\n", value<1>(), value<9>(), size<char>(), size<int>());
    printf("%d %d %d %d\n", named<char>(), named<int>(), rows<1>(), rows<4>());
    printf("%d %d\n", a.in(), b.in());
    return 0;
}
