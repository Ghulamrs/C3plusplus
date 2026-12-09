// A base built by `: Base<T>(v)` whose class deletes its copy constructor, as <atomic>'s `__atomic_base`: a scalar reaches the
// copy only through `Base(T)`, a converting constructor, so the exact `Base(T)` wins and no temporary is made for the copy
// (Templates::rankedBest, copiesOwnClass). Another base keeps its copy and adds a move, both losing the same way.
#include "lifetime.h"

struct Lock {
    int n;
    Lock() : n(2) { lfBuilt(this, "Lock"); }
    ~Lock() { lfGone(this, "Lock"); }
};

template <class T> class Base {
public:
    Base() : v_() {}
    Base(T v) : v_(v) {}
    Base(const Base &) = delete;
    Base &operator=(const Base &) = delete;
    T get() const { return v_ + static_cast<T>(m_.n); }

protected:
    T v_;
    Lock m_;
};

template <class T> struct Counter : Base<T> {
    Counter() {}
    Counter(T v) : Base<T>(v) {}
    T next() { return ++this->v_; }
};

template <class T> struct Kept {
    Kept(T v) : v_(v) {}
    Kept(const Kept &o) : v_(o.v_ + 100) {}
    Kept(Kept &&o) : v_(o.v_ + 200) {}
    T v_;
};

template <class T> struct Holder : Kept<T> {
    Holder(T v) : Kept<T>(v) {}
};

int main() {
    lfWatch();
    {
        Counter<int> a(41);
        Counter<short> b(7);
        Holder<int> h(3);
        Holder<char> g('a');
        a.next();
        printf("%d %d %d %d\n", a.get(), static_cast<int>(b.get()), h.v_, static_cast<int>(g.v_));
    }
    return 0;
}
