// cx-rvT: the valid twins of three refusals - a static_assert over the parameters that holds, a braced scalar from a value of
// its own type, and `T &&` that collapses to an lvalue reference or binds a temporary of another type.
extern "C" int printf(const char *, ...);
template <class T> int sized(T v) { static_assert(sizeof(T) <= 8, "fits"); T k{v}; int n{3}; return static_cast<int>(k) + n; }
template <class T> int bound(T a) { T &&r = a; T &&m = static_cast<T &&>(a); long long &&w = a; return static_cast<int>(r + m + w); }
int main() {
    int i = 5;
    printf("%d %d %d\n", sized('a'), sized(7), sized(2.5));
    printf("%d %d\n", bound<const int &>(4), bound<int &>(i));
    return 0;
}
