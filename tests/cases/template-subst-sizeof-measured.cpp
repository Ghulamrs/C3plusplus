// [expr.sizeof], [temp.dep.expr]/3: a `sizeof` in a template's body whose type the binding names but does not hold, measured in
// the made body (-templates=subst): a class template's id completed there, an array by its bounds, a member's, an expression's.
extern "C" int printf(const char *, ...);

template <class T, int N> struct Row { T cells[N]; char tag; };
template <class T> struct One { T v; };
template <class T> struct Never;
template <class T> struct Never<T *> { T a, b, c; };
struct Pair { short a; char b; };

template <class T> int ofId() { return (int)sizeof(One<T>) + (int)sizeof(One<One<T> >) * 100; }
template <class T, int N> int ofIdValue() { return (int)sizeof(Row<T, N + 1>); }
template <class T> int ofPartial() { return (int)sizeof(Never<T *>); }
template <template <class> class C, class T> int ofBound() { return (int)sizeof(C<T>); }
template <class T, int N> int ofArray() { return (int)sizeof(T[N]) + (int)sizeof(T[2][3]) * 100 + (int)sizeof(T[N][2]) * 10000; }
template <class T> int ofFixed() { return (int)sizeof(T[4]) + (int)sizeof(T[2][3]) * 100; }
template <class T, class U = T *> int ofPointee(T x, U p = 0) { return (int)sizeof(*p) + (int)sizeof(x) * 10; }
template <class T> int ofReference(T &&x) { return (int)sizeof(T) * 10 + (int)sizeof x; }
template <class T> int ofSum(T x) { return (int)sizeof(x + 1) + (int)sizeof(x + 1.0) * 10 + (int)sizeof(!x) * 100; }
template <int N, int M> int ofLocal() { Row<int, N + M> r; r.tag = 1; return (int)sizeof(r.cells) + (int)sizeof(r) * 100 + r.tag; }

template <class T, int N> struct Held {
    T slot[N];
    T one;
    int bytes() const { return (int)sizeof slot + (int)sizeof(slot[0]) * 100; }
    int all() const { return (int)sizeof(this->slot) * 100 + (int)sizeof one; }
    int count() const;
    template <class U> int with() const { return (int)sizeof(Row<U, N>) + (int)sizeof slot * 100; }
};
template <class T, int N> int Held<T, N>::count() const { return (int)(sizeof slot / sizeof slot[0]) + (int)sizeof(Row<T, N>) * 100; }

template <class T, int N> struct Grid { T more[2][N]; int bytes() const { return (int)sizeof more + (int)sizeof(more[0][0]) * 100; } };
template <int... Ns> struct Counted { int count() const { return (int)sizeof...(Ns); } int out() const; };
template <int... Ns> int Counted<Ns...>::out() const { return (int)sizeof...(Ns) * 10 + 1; }

int main() {
    printf("%d %d %d\n", ofId<char>(), ofId<Pair>(), ofId<double>());
    printf("%d %d %d\n", ofIdValue<char, 4>(), ofIdValue<short, 1>(), ofIdValue<double, 2>());
    printf("%d %d\n", ofPartial<char>(), ofPartial<Pair>());
    printf("%d %d %d\n", ofBound<One, short>(), ofBound<One, double>(), ofBound<One, Pair>());
    printf("%d %d %d\n", ofArray<short, 5>(), ofArray<Pair, 3>(), ofArray<char, 1>());
    printf("%d %d %d\n", ofFixed<short>(), ofFixed<Pair>(), ofFixed<char>());
    int i = 3;
    char ch = 'c';
    printf("%d %d\n", ofPointee(ch), ofPointee(2.5));
    printf("%d %d %d\n", ofReference(ch), ofReference(i), ofReference(2.5));
    printf("%d %d %d\n", ofSum(ch), ofSum(i), ofSum(2.5));
    printf("%d %d\n", ofLocal<2, 3>(), ofLocal<1, 1>());
    Held<short, 3> s;
    Held<double, 2> d;
    s.one = 1;
    d.one = 1;
    printf("%d %d %d %d %d\n", s.bytes(), s.all(), s.count(), s.with<char>(), Grid<short, 3>().bytes());
    printf("%d %d %d %d %d\n", d.bytes(), d.all(), d.count(), d.with<int>(), Grid<double, 2>().bytes());
    printf("%d %d %d\n", Counted<4, 5, 6>().count(), Counted<>().count(), Counted<9, 9>().out());
    return 0;
}
