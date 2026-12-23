// cx-m87v: a class template whose base over its parameters is polymorphic - the read knew no table, so the class made under
// -templates=subst takes the base's: an override written without `virtual`, one that hides, one the binding alone makes an
// override (`mix(int)` over `mix(T)`), an inherited slot, a pure one, and the implicit destructor virtual through the base's.
#include "lifetime.h"

struct Held {
    int v;
    Held(int x);
    Held(const Held &o);
    ~Held();
};
Held::Held(int x) : v(x) { lfBuilt(this, "Held"); }
Held::Held(const Held &o) : v(o.v) { lfBuilt(this, "Held"); }
Held::~Held() { lfGone(this, "Held"); }

template <class T> struct Base {
    T scale;
    Base(T s) : scale(s) {}
    virtual ~Base() {}
    virtual int area() const = 0;
    virtual int mix(T) { return 1; }
    virtual int kept() const { return 2; }
    int through() const { return area() + kept(); }
};

template <class T> struct Leaf : Base<T> {
    Held held;
    T side;
    Leaf(T s, int h) : Base<T>(s), held(h), side(s) {}
    int area() const { return static_cast<int>(side) * held.v; }
    int mix(int k) { return 10 + k; }
    int kept(int k) { return k; }
};

int asBase(Base<int> &b) { return b.area() * 100 + b.mix(3); }
int asBase(Base<double> &b) { return b.area() * 100 + b.mix(3.0); }

int main() {
    lfWatch();
    {
        Leaf<int> a(2, 5);
        Leaf<double> b(3.0, 7);
        printf("%d %d\n", asBase(a), asBase(b));
        printf("%d %d %d %d\n", a.through(), b.through(), a.kept(9), b.mix(4));
        Base<int> *p = new Leaf<int>(4, 6);
        printf("%d\n", p->through());
        delete p;
    }
    return 0;
}
