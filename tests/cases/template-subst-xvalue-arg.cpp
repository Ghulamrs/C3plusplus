// R5-c step 24: an argument that is a call returning a scalar's rvalue reference - an xvalue, ranked as an rvalue of its type
// ([over.ics.ref]) - passed to a member a dependent name finds, `add(x, take(w))` and `add(x, std::move(w))`.
#include <stdio.h>
#include <utility>

int &&take(int &x);
int &&take(int &x) { return static_cast<int &&>(x); }

const int &&keep(const int &x);
const int &&keep(const int &x) { return static_cast<const int &&>(x); }

template <class T> struct Acc {
    T sum;
    int seen;
    void add(T x, int w) { sum = sum + x * w; seen++; }
    void add(T x, double w) { sum = sum + x * static_cast<T>(w * 2.0); seen += 10; }
    void addTaken(T x, int &w) { add(x, take(w)); }
    void addMoved(T x, int w) { add(x, std::move(w)); }
    void addKept(T x, const int &w) { add(x, keep(w)); }
};

int main() {
    Acc<int> a;
    a.sum = 0;
    a.seen = 0;
    int w = 3;
    a.addTaken(2, w);
    a.addMoved(5, 4);
    a.addKept(1, w);
    printf("%d %d\n", a.sum, a.seen);
    Acc<long long> b;
    b.sum = 100;
    b.seen = 0;
    b.addTaken(7, w);
    b.addMoved(-2, 6);
    printf("%lld %d\n", b.sum, b.seen);
    return 0;
}
