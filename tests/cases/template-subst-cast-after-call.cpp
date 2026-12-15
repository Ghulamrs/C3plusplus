#include <cstdio>
#include <vector>
#include <string>
template <class E> struct Count {
    int last(const std::vector<E> &s) const { return static_cast<int>(s.size()) - 1; }
    long width(const std::vector<E> &s) const { return (long)s.size() * 2; }
    double half(const std::basic_string<E> &t) const { return static_cast<double>(t.size()) / 2; }
};
int main() {
    std::vector<int> v(5, 1);
    std::string t("abc");
    Count<int> c;
    Count<char> d;
    std::printf("%d %ld %.1f\n", c.last(v), c.width(v), d.half(t));
}
