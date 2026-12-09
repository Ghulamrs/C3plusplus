// R5: <memory>'s `operator==(const unique_ptr<T> &, nullptr_t)` - `!a` over a class lvalue, contextually converted to bool
// by the class's own conversion function (an explicit one taken), through a reference parameter and a by-value one.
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

template <class T> struct Flag {
    T n;
    explicit Flag(T v);
    operator bool();
};
template <class T> Flag<T>::Flag(T v) : n(v) {}
template <class T> Flag<T>::operator bool() { return n > 0; }

template <class T> bool operator==(const Box<T> &a, decltype(nullptr)) { return !a; }
template <class T> bool operator==(decltype(nullptr), const Box<T> &a) { return !a; }
template <class T> int down(Flag<T> &f) { return !f ? 10 : 20; }

int main() {
    int x = 5;
    double y = 2.5;
    Box<int> a(&x), b(0);
    Box<double> d(&y), e(0);
    printf("%d %d %d %d\n", a == nullptr, b == nullptr, nullptr == d, nullptr == e);
    Flag<char> c(7);
    Flag<int> k(-4);
    printf("%d %d\n", down(c), down(k));
    return 0;
}
