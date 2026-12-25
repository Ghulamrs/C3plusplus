// cx-m87ap: a member body's local enumerator over a sizeof, the class's value parameter and its own enumerators, each value the
// binding's; and a const local made from the class's enumerator, read from its slot.
extern "C" int printf(const char *, ...);
template <class T> struct A {
    enum { own = sizeof(T) + 1 };
    int size() { enum { E = sizeof(T), F, G = E * 3 }; return E * 100 + F * 10 + G; }
    int based() { enum K { A1 = sizeof(T), B1 }; int v = B1; return A1 * 10 + v; }
    int through() { enum { E = own * 2, F }; return E + F * 100; }
    template <class U> int both(U) { enum { E = sizeof(U) * 10 + sizeof(T) }; return E; }
};
template <class T, int N> struct B {
    enum { k = N + 1 };
    int size() const { enum { E = sizeof(T) * N, F }; return E * 100 + F; }
    int slot() const { const int twice = B::k * 2; const int more = twice + N; return more * 10 + twice; }
    int labelled(int i) const { enum { E = sizeof(T) + N }; switch (i) { case E: return 1; case E + 1: return 2; } return 3; }
};
template <class T, int N> int free() { enum { E = N + sizeof(T), F }; return E * 100 + F; }
int main() {
    A<char> a; A<int> b;
    printf("%d %d %d %d %d\n", a.size(), a.based(), a.through(), a.both(1), a.both('a'));
    printf("%d %d %d %d %d\n", b.size(), b.based(), b.through(), b.both(1), b.both('a'));
    B<char, 3> c; B<int, 5> d;
    printf("%d %d %d %d %d\n", c.size(), c.slot(), c.labelled(4), c.labelled(5), c.labelled(9));
    printf("%d %d %d %d %d\n", d.size(), d.slot(), d.labelled(4), d.labelled(9), d.labelled(10));
    printf("%d %d\n", free<char, 7>(), free<int, 2>());
    return 0;
}
