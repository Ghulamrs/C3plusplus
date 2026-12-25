// `T::s` under -templates=subst (cx-m87ar): a bound class's own public static object of a scalar named as a value - read, written,
// its address taken - is the made class's; a class template's is defined where it is named ([temp.inst]/3), not where it is only sized.
extern "C" int printf(const char *, ...);

struct P { int a; static int s; static double d; static const char *name; static int *where; };
int P::s = 7;
double P::d = 1.5;
const char *P::name = "pee";
int *P::where = &P::s;
template <class X> struct C { static int s; static X held; int a; };
template <class X> int C<X>::s = 40 + sizeof(X);
template <class X> X C<X>::held = 3;

template <class T> int read(T v, int k) { return v.a + k + T::s; }
template <class T> int bump(T v) { T::s += v.a; return ++T::s; }
template <class T> int *at(T) { return &T::s; }
template <class T> double mixed(T v) { return T::d * 2 + v.a; }
template <class T> int through(T) { return *T::where + T::name[1]; }
template <class T> int sized(T) { return static_cast<int>(sizeof(T::held)); }
template <class T> struct User {
    int get() const { return T::s * 2; }
    int both(T v) const { return T::s + v.a; }
};

int main() {
    P p = {3};
    C<char> c = {5};
    C<long long> w = {6};
    const int first = read(p, 1), bumped = bump(p);
    printf("%d %d %d\n", first, bumped, *at(p));
    printf("%g %d\n", mixed(p), through(p));
    const int second = read(c, 2), again = bump(c);
    printf("%d %d %d %d\n", second, again, *at(c), sized(w));
    User<P> u;
    User<C<char> > uc;
    printf("%d %d %d\n", u.get(), u.both(p), uc.get());
    return 0;
}
