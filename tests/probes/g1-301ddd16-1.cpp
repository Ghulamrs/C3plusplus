#include <cstdio>
#include <string>
#include <utility>
int constEq = 0, mutEq = 0, lessByValue = 0, copies = 0;
struct Term {
    int kind;
    std::string name;
    Term(int k, const char *n) : kind(k), name(n) {}
    Term(const Term &o) : kind(o.kind), name(o.name) { ++copies; }
    bool operator==(const Term &o) const { ++constEq; return kind == o.kind && name == o.name; }
    bool operator==(const Term &o) { ++mutEq; return kind == o.kind && name == o.name; }
    bool operator<(Term o) const { ++lessByValue; return kind != o.kind ? kind < o.kind : name < o.name; }
    bool operator==(int k) const { return kind == k; }
    Term operator+(const Term &o) const { return Term(kind + o.kind, (name + o.name).c_str()); }
    int operator[](int i) const { return name[i]; }
    bool operator!() const { return kind == 0; }
};
template <class A, class B> struct Two { A first; B second; Two(const A &a, const B &b) : first(a), second(b) {} };
template <class A, class B> bool eq(const Two<A, B> &a, const Two<A, B> &b) { return a.first == b.first && a.second == b.second; }
template <class A, class B> bool eqm(Two<A, B> &a, Two<A, B> &b) { return a.first == b.first && a.second == b.second; }
template <class A, class B> bool mixed(Two<A, B> &a, const Two<A, B> &b) { return a.first == b.first; }
template <class A, class B> bool rmixed(const Two<A, B> &a, Two<A, B> &b) { return a.first == b.first; }
template <class A, class B> bool lt(const Two<A, B> &a, const Two<A, B> &b) { return a.first < b.first; }
template <class A, class B> int other(const Two<A, B> &a, const Two<A, B> &b) { return (a.first == 1) + (a.first + b.first).kind * 10 + a.first[0] + !b.first * 1000; }
int main() {
    Two<Term, long> a(Term(1, "x"), 2), b(Term(1, "x"), 2), c(Term(1, "y"), 2);
    std::pair<const Term, long> pa(Term(1, "x"), 2), pb(Term(1, "x"), 2);
    std::pair<Term, int> pd(Term(2, "p"), 5), pe(Term(2, "q"), 5);
    copies = 0;
    int r1 = eq(a, b), r2 = eq(a, c), r3 = eqm(a, b), r4 = mixed(a, c), r5 = rmixed(a, b), r6 = lt(a, c), r7 = other(a, c);
    std::printf("%d %d %d %d %d %d %d const=%d mut=%d less=%d copies=%d\n", r1, r2, r3, r4, r5, r6, r7, constEq, mutEq, lessByValue, copies);
    int s1 = pa == pb, s2 = pa != pb, s3 = pd == pe, s4 = pd < pe;
    std::printf("%d %d %d %d const=%d mut=%d less=%d\n", s1, s2, s3, s4, constEq, mutEq, lessByValue);
    return 0;
}
