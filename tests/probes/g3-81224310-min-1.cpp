#include <cstdio>
int conv = 0;
template <class A, class B> struct Pr {
    A first; B second;
    Pr(const A &a, const B &b) : first(a), second(b) {}
    template <class U, class V> Pr(const Pr<U, V> &p) : first(p.first), second(p.second) { conv++; }
};
int main() {
    Pr<int, int> a(1, 1);
    Pr<int, char> b(5, 'a');
    Pr<Pr<int, int>, Pr<int, char> > ab(a, b);
    Pr<Pr<Pr<int, int>, Pr<int, char> >, double> all(ab, 0.5);
    std::printf("%d %c %d\n", all.first.first.second, all.first.second.second, conv);
    return 0;
}
