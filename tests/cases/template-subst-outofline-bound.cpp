// Members of a class template defined out of line - functions, a constructor and a destructor - made from the read
// bound to the class door's read of their class (cx-m86f), each under two bindings.
#include <cstdio>

template <class T> struct Cell {
    T v;
    int n;
    Cell(T x, int k);
    ~Cell();
    T get() const;
    void add(T x);
    int count() const;
};

template <class T> Cell<T>::Cell(T x, int k) : v(x), n(k) { std::printf("make %d\n", n); }
template <class T> Cell<T>::~Cell() { std::printf("gone %d\n", n); }
template <class T> T Cell<T>::get() const { return v; }
template <class T> void Cell<T>::add(T x) { v = v + x; n++; }
template <class T> int Cell<T>::count() const { return n * 2 + static_cast<int>(sizeof(T)); }

int main() {
    Cell<int> a(3, 1);
    a.add(4);
    std::printf("%d %d\n", a.get(), a.count());
    Cell<double> b(1.5, 2);
    b.add(0.25);
    std::printf("%.2f %d\n", b.get(), b.count());
    return 0;
}
