// A class template made from the read whose written constructor builds its base, a specialization of another template, by
// that base's constructor: `: Base<T>(v)`, as <atomic>'s `__atomic_integral(T v) : __atomic_base<T>(v)`. The read chooses the
// base's constructor from the typed arguments (Templates::basesBuilt), and the lowering finds the base by its template's name.
#include "lifetime.h"

struct Lock {
    int n;
    Lock() : n(1) { lfBuilt(this, "Lock"); }
    ~Lock() { lfGone(this, "Lock"); }
};

template <class T> class Base {
public:
    Base() : v_() {}
    Base(T v) : v_(v) {}
    Base(T v, T w) : v_(v + w) {}
    T get() const { return v_ + static_cast<T>(m_.n); }

protected:
    T v_;
    Lock m_;
};

template <class T> struct Counter : Base<T> {
    Counter() {}
    Counter(T v) : Base<T>(v) {}
    Counter(T v, T w) : Base<T>(v, w) {}
    T next() { return ++this->v_; }
};

template <class T> struct Plain : Base<T> {
    Plain(T v) : Base<T>(v) {}
};

int main() {
    lfWatch();
    {
        Counter<int> a(41);
        Counter<long long> b(5, 6);
        Counter<short> c;
        Plain<char> d('a');
        a.next();
        printf("%d %lld %d %d\n", a.get(), b.get(), static_cast<int>(c.get()), static_cast<int>(d.get()));
    }
    return 0;
}
