// R5-c, step (1): a class template's member function calling its own members by name on `this` - `f(x)`,
// overloaded, const, void and value-returning, through another member - made from the read under -templates=subst;
// a virtual one is refused by name and replays; a base's at offset zero is made (template-subst-thisbase).
extern "C" int printf(const char *, ...);

struct Base { int b; int twice(int x) const { return 2 * x + b; } };

template <class T> struct Acc : Base {
    T total;
    int steps;
    void set(T t, int n) { total = t; steps = n; b = 1; }
    T get() const { return total; }
    int count() const { return steps; }
    int count(int k) const { return steps * k; }
    void add(T v) { total = total + v; tick(); }
    void tick() { steps = steps + 1; }
    void ticks(int n) { for (int i = 0; i < n; i++) tick(); }
    T scaled(int k) const { return this->get() * k + count(); }
    int weighed(int k) const { return count(k) + count(); }
    int both() const { return count() + twice(steps); }
};

template <class T> struct Vir {
    T v;
    virtual int kind() const { return 1; }
    int asked() const { return kind() + 2; }
};

int main() {
    Acc<int> a;
    Acc<double> d;
    Vir<long long> w;
    a.set(5, 0);
    d.set(1.5, 2);
    a.add(3);
    a.ticks(3);
    d.add(0.5);
    printf("%d %d %g %d\n", a.get(), a.count(), d.get(), d.count());
    printf("%d %g %d %d %d %d\n", a.scaled(2), d.scaled(4), a.weighed(3), a.both(), d.both(), w.asked());
    return 0;
}
