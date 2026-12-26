// A class template holding objects of its own class as static data members, defined out of line as `Only<T> Only<T>::one;`: with a
// constructor and without, a const one, and one of a class template over the same parameter.
extern "C" int printf(const char *, ...);

template <class T> class Only {
    T value_;
    static Only one;
    Only() : value_(T(7)) { printf("made %d\n", (int)sizeof(T)); }
public:
    static Only &get() { return one; }
    void put(T v) { value_ = v; }
    T value() const { return value_; }
};
template <class T> Only<T> Only<T>::one;

template <class T> struct Counts { T n; int uses; static Counts all; static Counts spare; };
template <class T> Counts<T> Counts<T>::all;
template <class X> Counts<X> Counts<X>::spare;

template <class T> struct Cell { T v; Cell() : v(T(3)) {} };
template <class T> struct Row { static const Cell<T> origin; };
template <class T> const Cell<T> Row<T>::origin;

int main() {
    Only<char>::get().put('c');
    Only<short>::get().put(12);
    printf("%c %d\n", Only<char>::get().value(), Only<short>::get().value());
    Counts<double>::all.n += 1.5;
    Counts<double>::all.uses++;
    Counts<int>::spare.uses += 4;
    printf("%.1f %d %d %d\n", Counts<double>::all.n, Counts<double>::all.uses, Counts<int>::spare.n, Counts<int>::spare.uses);
    printf("%d %.1f\n", Row<int>::origin.v, Row<double>::origin.v);
    return 0;
}
