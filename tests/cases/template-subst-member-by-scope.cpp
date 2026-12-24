// `Base<T>::f(x)` of a member other than static in a made body: ranked as a member call on `this`, the final overrider passed by.
extern "C" int printf(const char *, ...);

template <class T> struct Base {
    T v;
    Base() : v(3) {}
    virtual int f(int a) { return a + v; }
    int f(double) const { return 7; }
    int only() const { return v * 2; }
    static int s(int a) { return a - 1; }
};
template <class T> struct Derived : Base<T> {
    int f(int) { return -1; }
    int g(int a) { return Base<T>::f(a) + this->f(a); }
    int h() const { return Base<T>::f(1.5) * 100 + Base<T>::only() * 10 + Base<T>::s(3); }
};

int main() {
    Derived<int> d;
    Derived<char> e;
    printf("%d %d\n", d.g(4), d.h());
    printf("%d %d\n", e.g(5), e.h());
    return 0;
}
