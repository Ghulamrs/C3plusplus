// R5 (m8r5e26): a member template's `typename enable_if<...>::type` default - vector's and string's iterator constructors, a hand-made twin.
#include <stdio.h>
#include <string>
#include <vector>
#include <type_traits>

template <class T> struct Box {
    T v;
    Box(int n, T x) : v(x * n) {}
    template <class It, class = typename std::enable_if<!std::is_integral<It>::value>::type>
    Box(It a, It b) : v(*a + *(b - 1)) {}
};

int main() {
    int a[3] = { 1, 2, 3 };
    std::vector<int> v(a, a + 3);
    std::vector<int> w(2, 7);
    const char s[] = "abc";
    std::string t(s, s + 3);
    Box<int> b(a, a + 3);
    Box<int> c(2, 5);
    printf("%d %d %d %d %s %d %d\n", static_cast<int>(v.size()), v[2], static_cast<int>(w.size()), w[1], t.c_str(), b.v, c.v);
    return 0;
}
