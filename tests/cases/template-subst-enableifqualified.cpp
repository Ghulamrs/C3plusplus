#include <cstdio>
#include <type_traits>
namespace ns {
template <class T> struct IsInt { enum { value = 0 }; };
template <> struct IsInt<int> { enum { value = 1 }; };
}
template <class T> struct Vec {
    int n;
    Vec(int a, int b) : n(a + b) {}
    template <class It, class = typename std::enable_if<!std::is_integral<It>::value>::type>
    Vec(It f, It l) : n(static_cast<int>(l - f) * 100) {}
    template <class U, class = typename std::enable_if<ns::IsInt<U>::value>::type>
    int twice(U u) const { return 2 * u + n; }
};
int main() {
    int a[3] = { 1, 2, 3 };
    Vec<int> v(1, 2);
    Vec<int> w(a, a + 3);
    std::printf("%d %d %d\n", v.n, w.n, w.twice(4));
    return 0;
}
