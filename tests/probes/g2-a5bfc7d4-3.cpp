#include <cstdio>
#include <utility>
#include <string>
struct Ver {
    int major, minor;
    Ver(int a, int b = 0) : major(a), minor(b) {}
};
bool operator<(const Ver &a, const Ver &b) { return a.major < b.major || (a.major == b.major && a.minor < b.minor); }
bool operator==(const Ver &a, const Ver &b) { return a.major == b.major && a.minor == b.minor; }
struct Tag {
    const char *t;
    Tag(const char *s) : t(s) {}
    Tag(const std::string &s) : t(s.c_str()) {}
    bool operator<(const Tag &o) const { return t[0] < o.t[0]; }
    bool operator==(const Tag &o) const { return t[0] == o.t[0]; }
};
int main() {
    std::pair<Ver, int> a(Ver(1, 2), 3), b(Ver(1, 3), 0);
    std::pair<std::pair<Ver, Tag>, int> c(std::make_pair(Ver(2), Tag("x")), 1), d(std::make_pair(Ver(2), Tag("y")), 0);
    std::pair<int, std::pair<Tag, Ver> > e(1, std::make_pair(Tag("m"), Ver(5, 5))), f(1, std::make_pair(Tag("m"), Ver(5, 6)));
    std::pair<std::pair<Ver, Ver>, std::pair<Tag, Tag> > g(std::make_pair(Ver(1), Ver(2)), std::make_pair(Tag("a"), Tag("b"))),
        h(std::make_pair(Ver(1), Ver(2)), std::make_pair(Tag("a"), Tag("c")));
    std::printf("%d %d %d %d %d %d %d %d\n", a < b, b < a, c < d, d < c, e < f, f < e, g < h, h < g);
    std::printf("%d %d %d %d %d %d\n", a == b, c == d, e != f, g == h, g <= h, h >= g);
    return 0;
}
