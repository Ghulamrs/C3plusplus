#include <cstdio>
#include <string>
#include <utility>

struct Term {
    int kind;
    std::string name;
    bool operator==(const Term &o) const { return kind == o.kind && name == o.name; }
    bool operator<(const Term &o) const { return kind != o.kind ? kind < o.kind : name < o.name; }
};

int main() {
    std::pair<const Term, long> a(Term{1, "x"}, 2), b(Term{1, "x"}, 2), c(Term{1, "y"}, 2);
    std::pair<Term, int> d(Term{2, "p"}, 5), e(Term{2, "q"}, 5);
    std::printf("%d %d %d %d %d\n", a == b, a == c, a != c, d < e, e <= d);
    return 0;
}
