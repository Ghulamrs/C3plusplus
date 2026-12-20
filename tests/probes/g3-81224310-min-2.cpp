#include <cstdio>
template <class A, class B> struct Pr {
    A first; B second;
    Pr(const A &a, const B &b) : first(a), second(b) {}
    template <class U, class V> Pr(const Pr<U, V> &p) : first(p.first), second(p.second) {}
};
int main() {
    Pr<Pr<int, int>, char> q(Pr<int, int>(1, 2), 'c');
    Pr<Pr<long, long>, char> p(q);
    std::printf("%ld %c\n", p.first.second, p.second);
    return 0;
}
