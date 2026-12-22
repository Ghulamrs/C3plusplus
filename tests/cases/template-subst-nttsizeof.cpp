// M8.6 round 14: a function template over an int value pack whose body reads it only as `sizeof...(Ns)`, made from the read
// under -templates=subst - the pack deduced from a class argument by value, a pointer and a reference, empty, beside a type
// parameter and an int parameter, and given explicitly.
extern "C" int printf(const char *, ...);

template <int... Ns> struct List { int tag; };

template <int... Ns> int count(List<Ns...>) { return sizeof...(Ns); }
template <int... Ns> int viaPointer(const List<Ns...> *) { return (int)sizeof...(Ns) * 10; }
template <int... Ns> int viaReference(const List<Ns...> &) { return (int)sizeof...(Ns) + 100; }
template <class T, int... Ns> T scaled(T t, const List<Ns...> &) { return t * (T)sizeof...(Ns); }
template <int M, int... Ns> int plus(const List<Ns...> &) { return M + (int)sizeof...(Ns); }
template <int... Ns> unsigned long long wide() { return sizeof...(Ns); }

int main() {
    List<1, 2, 3> three;
    List<> none;
    List<7> one;
    three.tag = none.tag = one.tag = 0;
    printf("%d %d %d\n", count(three), count(none), count(one));
    printf("%d %d %d\n", viaPointer(&three), viaReference(none), viaReference(one));
    printf("%g %d %d\n", scaled(1.5, three), plus<40>(three), plus<5>(none));
    printf("%d %d\n", (int)wide<1, 2, 3, 4>(), (int)wide<>());
    return 0;
}
