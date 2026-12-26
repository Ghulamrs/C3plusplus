// [temp.dep.candidate]: a dependent call is resolved over what the definition's lookup found and what argument-dependent lookup finds at the
// instantiation - a class passed by value or by reference, an enumeration, a class's own enumerator - and nothing else.
extern "C" int printf(const char *, ...);

int weigh(int) { return 1; }
template <class T> int both(T t) { return weigh(t) * 100 + weigh(1); }
template <class T> struct Holder { T held; int get() const { return weigh(held) + weigh('a'); } int pass(T t) { return weigh(t); } };

namespace shop {
    int price(int v) { return v * 2; }
    template <class T> int use(T t) { return price(t) + price(1); }
    struct Item { int cost; };
    enum Kind { Small = 3, Large = 7 };
    enum class Size { Tight = 1, Loose = 2 };
    int weigh(Item i) { return i.cost; }
    int weigh(Kind k) { return k * 10; }
    int weigh(Size s) { return static_cast<int>(s) * 1000; }
    int price(double) { return 5000; }
    int price(Item i) { i.cost++; return i.cost; }
    struct Held { int v; Held(int n) : v(n) {} Held(const Held &o) : v(o.v + 100) {} };
    int weigh(Held h) { return h.v; }
    int weigh(const Item *i) { return i->cost + 1; }
}
int weigh(double) { return 2; }
struct Plain { char c[3]; };
int weigh(Plain p) { return p.c[1]; }
template <class T> int only(T t) { return probe(t); }
namespace other { struct Seen { int n; }; int probe(Seen s) { s.n *= 2; return s.n; } int probe(const Seen *s) { return s->n; } }

const char *kind(int) { return "int"; }
const char *kind(long long) { return "wide"; }
const char *kind(double) { return "double"; }
template <int N> struct Meter {
    enum Limit { Low = 1, High = N };
    enum Span : long long { Wide = N * 1000000000LL };
    static int level;
};
template <int N> int Meter<N>::level = N;
template <int N> void kinds() {
    typedef Meter<N> X;
    printf("%s %s %s %s\n", kind(X::Low), kind(X::Wide), kind(X::level), kind(X::High + 0.5));
}

int main() {
    shop::Item i = { 9 };
    Plain p = { { 4, 5, 6 } };
    shop::Held k(4);
    printf("%d %d %d %d\n", both(2.5), both('c'), both(i), both(p));
    printf("%d %d %d %d\n", both(shop::Large), both(shop::Size::Loose), both(&i), both(k));
    Holder<shop::Item> h = { { 11 } };
    Holder<double> d = { 1.5 };
    printf("%d %d %d %d\n", h.get(), h.pass(i), d.get(), d.pass(2));
    printf("%d %d %d\n", shop::use(1.5), shop::use(i), i.cost);
    other::Seen s = { 21 };
    printf("%d %d %d\n", only(s), only(&s), s.n);
    kinds<2>();
    kinds<9>();
    return 0;
}
