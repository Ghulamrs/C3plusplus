// A member built in a mem-initialiser from a const object of its own class is copied by the class's copy constructor,
// never by a constructor template's specialization that binds as well ([class.copy]/2, [over.match.best]/1).
#include <cstdio>

static int converted;

template <class A, class B> struct Pr {
    A first;
    B second;
    Pr(const A &a, const B &b) : first(a), second(b) {}
    template <class U, class V> Pr(const Pr<U, V> &p) : first(p.first), second(p.second) { converted++; }
};

int main() {
    Pr<int, int> a(1, 2);
    Pr<int, char> b(5, 'a');
    Pr<Pr<int, int>, Pr<int, char> > ab(a, b);
    Pr<Pr<Pr<int, int>, Pr<int, char> >, double> all(ab, 0.5);
    Pr<long, long> wide(a);
    std::printf("%d %c %ld %d\n", all.first.first.second, all.first.second.second, wide.second, converted);
    return 0;
}
