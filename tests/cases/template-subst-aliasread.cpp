// [temp.alias]/2: an alias template's id is its type-id with the arguments substituted, made from the alias's one read:
// a declarator over the parameter, a class template's id (its value parameter folded, a pack, a nested alias), a member
// type, a function type and an array, used in the program, in a signature, in a class template and in its member body.
extern "C" int printf(const char *, ...);

template <class T, int N> struct Arr { T a[N]; int size() const { return N; } };
template <class... Ts> struct Count { static const int value = sizeof...(Ts); };
template <class T> struct Trait { typedef const T *type; typedef T plain; };
template <template <class> class C, class T> struct Holder { C<T> c; };
template <class T> struct Box { T v; };

template <class T> using Ptr = T *;
template <class T> using PtrPtr = Ptr<Ptr<T> >;
template <class T> using CRef = const T &;
template <class T> using Four = Arr<T, 4>;
template <int N> using Ints = Arr<int, N>;
template <int N> using More = Arr<char, N + 1>;
template <class T, int N> using Raw = T[N];
template <int N> using Long = int[N + 2];
template <class T> using View = typename Trait<T>::type;
template <class R, class A> using Fn = R (*)(A);
template <class... Ts> using CountOf = Count<Ts...>;
template <template <class> class C> using IntIn = Holder<C, int>;
template <class T, class U = Ptr<T> > using Defaulted = Arr<U, 2>;
template <class T> using Boxed = Box<T>;

template <class T> T first(Ptr<T> p) { return *p; }
template <class T> int sizeOf(CRef<Four<T> > a) { return a.size() + static_cast<int>(sizeof(a.a[0])); }
int width(Ints<6> &v) { return v.size(); }

template <class T> class Keeper {
public:
    Keeper(CRef<T> v) : at_(0) { box_.v = v; }
    Ptr<T> begin() { return &box_.v; }
    View<T> view() const { return &box_.v; }
    T twice() { PtrPtr<T> pp = &at_; *pp = begin(); return **pp + *view(); }
private:
    Boxed<T> box_;
    Ptr<T> at_;
};

int half(int n) { return n / 2; }

int main() {
    int n = 9;
    Ptr<int> p = &n;
    PtrPtr<int> pp = &p;
    CRef<int> r = n;
    printf("%d %d %d %d\n", **pp, first(p), first<int>(&n), r);

    Four<char> c = { { 'a', 'b', 'c', 'd' } };
    Ints<6> six;
    More<3> more;
    printf("%d %d %d\n", sizeOf<char>(c), width(six), more.size());

    Raw<short, 5> raw = { 1, 2, 3, 4, 5 };
    Long<3> five = { 1 };
    printf("%d %d %d\n", static_cast<int>(sizeof raw), static_cast<int>(sizeof five), raw[4] + five[0]);

    View<int> v = p;
    Fn<int, int> f = half;
    printf("%d %d %d\n", *v, f(n), CountOf<int, char, Ptr<int> >::value + CountOf<>::value);

    IntIn<Box> in;
    in.c.v = 4;
    IntIn<Boxed> through;
    through.c.v = 5;
    Defaulted<int> two = { { p, p } };
    printf("%d %d %d\n", in.c.v, through.c.v, *two.a[1]);

    Keeper<int> k(21);
    Keeper<short> s(4);
    printf("%d %d %d\n", k.twice(), s.twice(), *s.begin());
    return 0;
}
