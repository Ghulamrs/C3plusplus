// R5 (m8r5e49): a by-value local of a class the read named over the class's parameter though it does not depend on it
// (`Guard<Lock> h(m_);`, <atomic>'s `lock_guard<mutex> h(m_);`), made where it is declared and destroyed at the scope's end (ledger 0).
#include "lifetime.h"

struct Lock { int held, taken; void lock(); void unlock(); };
void Lock::lock() { held++; taken++; }
void Lock::unlock() { held--; }

template <class L> struct Guard { L &l; explicit Guard(L &x); ~Guard(); };
template <class L> Guard<L>::Guard(L &x) : l(x) { l.lock(); lfBuilt(this, "Guard"); }
template <class L> Guard<L>::~Guard() { l.unlock(); lfGone(this, "Guard"); }

template <class T> struct Cell {
    T v_;
    mutable Lock m_;
    void store(T v) { Guard<Lock> h(m_); v_ = v; }
    T load() const { Guard<Lock> h(m_); return v_; }
    T swap(T v) {
        Guard<Lock> h(m_);
        T was = v_;
        v_ = v;
        return was;
    }
    bool held() const { Guard<Lock> h(m_); return m_.held == 1; }
};

int main() {
    lfWatch();
    Cell<int> a = { 0, { 0, 0 } };
    Cell<double> b = { 0, { 0, 0 } };
    a.store(4);
    b.store(2.5);
    printf("%d %.1f\n", a.load(), b.load());
    printf("%d %.1f\n", a.swap(9), b.swap(1.5));
    const int x = a.load(), y = a.held();
    printf("%d %d %d %d\n", x, y, a.m_.held, a.m_.taken);
    const double u = b.load();
    const int w = b.held();
    printf("%.1f %d %d %d\n", u, w, b.m_.held, b.m_.taken);
    return 0;
}
