// R5: <memory>'s `operator!=(const unique_ptr<T> &, nullptr_t)` - `(bool)a` over a class lvalue, made by the class's own
// conversion function (an explicit one taken by the cast), and `(int)c` the same over another class.
#include <cstdio>

template <class T> class Box {
public:
    explicit Box(T *p);
    explicit operator bool() const;
private:
    T *p_;
};
template <class T> Box<T>::Box(T *p) : p_(p) {}
template <class T> Box<T>::operator bool() const { return p_ != 0; }

template <class T> struct Cnt {
    T n;
    explicit Cnt(T v);
    operator int() const;
};
template <class T> Cnt<T>::Cnt(T v) : n(v) {}
template <class T> Cnt<T>::operator int() const { return n * 2; }

template <class T> bool operator!=(const Box<T> &a, decltype(nullptr)) { return (bool)a; }
template <class T> bool operator==(decltype(nullptr), const Box<T> &a) { return !(bool)a; }
template <class T> int doubled(const Cnt<T> &c) { return (int)c + 1; }

int main() {
    int x = 5;
    double y = 2.5;
    Box<int> a(&x), b(0);
    Box<double> d(&y), e(0);
    printf("%d %d %d %d\n", a != nullptr, b != nullptr, nullptr == d, nullptr == e);
    Cnt<char> c(7);
    Cnt<int> k(-4);
    printf("%d %d\n", doubled(c), doubled(k));
    return 0;
}
