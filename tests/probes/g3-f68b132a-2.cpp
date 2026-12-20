#include <cstdio>
int pushes = 0, cp = 0, mv = 0, gone = 0;
struct Item { int v; Item(int x) : v(x) {} Item(const Item &o) : v(o.v + 100) { cp++; } Item(Item &&o) : v(o.v + 1000) { o.v = -1; mv++; } ~Item() { gone++; } };
template <class T> struct Sink {
    T last; int n;
    Sink() : last(T()), n(0) {}
    void push_back(const T &t) { last = t; n++; pushes++; }
    void push_back(T &&t) { last = t; n += 10; pushes++; }
    void two(const T &a, const T &b) { last = a + b; n += 100; }
    void byval(T t) { last = t; n += 1000; }
};
struct ISink { int n, last; ISink() : n(0), last(0) {} void push_back(const Item &t) { last = t.v; n++; } void push_back(Item &&t) { last = t.v; n += 10; } };
struct Src {
    int k; Src(int x) : k(x) {}
    int f() const { return k; } const int &ref() const { return k; } double g() const { return k + 0.5; } int two(int a, int b) const { return k * a + b; }
    Item item() const { return Item(k); } const Item &iref() const { static Item s(77); return s; }
    const Src *self() const { return this; }
};
template <class A> long long run(const A &a, int n) {
    Sink<int> out; Sink<double> dout; Sink<long long> lout; Sink<const int *> pout;
    for (int i = 0; i < n; i++) {
        out.push_back(a[i]->f()); out.push_back(a[i]->ref()); out.push_back(a[i]->two(i, 3)); out.two(a[i]->f(), a[i]->f()); out.byval(a[i]->f());
        dout.push_back(a[i]->g()); dout.push_back(a[i]->f()); lout.push_back(a[i]->f()); lout.push_back(a[i]->self()->self()->f());
        pout.push_back(&a[i]->ref());
    }
    return out.n * 1000000LL + out.last * 10000 + dout.n * 100 + (long long)dout.last + lout.n + lout.last + *pout.last;
}
template <class A> int items(const A &a, int n) { ISink s; for (int i = 0; i < n; i++) { s.push_back(a[i]->item()); s.push_back(a[i]->iref()); } return s.n * 10000 + s.last; }
int main() {
    Src s1(2), s2(5); const Src *arr[2] = { &s1, &s2 }; Src *marr[2] = { &s2, &s1 };
    long long r0 = run(arr, 2), r1 = run(marr, 1); int r2 = items(arr, 2);
    std::printf("%lld %lld %d %d %d %d\n", r0, r1, r2, pushes, cp + mv, gone > 0);
    return 0;
}
