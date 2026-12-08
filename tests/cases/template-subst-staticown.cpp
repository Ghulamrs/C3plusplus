// A held member body naming a static member of its own class: by name, qualified, a folded one, and through a static member function.
#include <cstdio>

template <class T> struct Counter {
    static int made;
    static const int base = 7;
    T v;
    Counter(T x);
    int bump() { made++; return made + base; }
    int both() const { return Counter::made * 100 + Counter<T>::base; }
    static int total() { return made * 10; }
    int self() const { return v + base; }
};
template <class T> int Counter<T>::made = 0;
template <class T> Counter<T>::Counter(T x) : v(x) {}

int main() {
    Counter<int> a(1);
    Counter<char> b('a');
    int x = a.bump();
    int y = a.bump();
    int z = b.bump();
    std::printf("%d %d %d\n", x, y, z);
    std::printf("%d %d\n", a.both(), b.both());
    std::printf("%d %d\n", Counter<int>::total(), Counter<char>::total());
    std::printf("%d %d\n", a.self(), b.self());
    return 0;
}
