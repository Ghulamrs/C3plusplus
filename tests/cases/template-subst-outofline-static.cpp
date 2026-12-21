// A class template's functions defined out of line beside a static data member defined out of line: the functions are
// made from the read bound to the class door's read (cx-m86o), the data member's definition replays after them.
#include <cstdio>

template <class T> struct Tally {
    static int made;
    static T base;
    T v;
    explicit Tally(T x);
    T get() const;
    void add(T x);
    int total() const;
};

template <class T> int Tally<T>::made = 10;
template <class T> T Tally<T>::base = T(2);
template <class T> Tally<T>::Tally(T x) : v(x) { made++; }
template <class T> T Tally<T>::get() const { return v + base; }
template <class T> void Tally<T>::add(T x) { v = v + x; }
template <class T> int Tally<T>::total() const { return made * 3 + static_cast<int>(sizeof(T)); }

int main() {
    Tally<int> a(3);
    a.add(4);
    std::printf("%d %d\n", a.get(), a.total());
    Tally<double> b(1.5);
    Tally<double> c(0.5);
    b.add(c.get());
    std::printf("%.2f %d %d\n", b.get(), b.total(), Tally<double>::made);
    return 0;
}
