// A static member folded under the class's binding (deque's `block`, from sizeof(T)) read by a held member body: typed by the
// made class's value, not by the read's fold over its stand-in.
#include <deque>
#include <stdio.h>

template <class T> struct Box {
    static const unsigned per = sizeof(T) < 8 ? 64 / sizeof(T) : 4;
    unsigned n = 0;
    unsigned slots(unsigned k) const { return (k + per - 1) / per; }
    unsigned last(unsigned k) const { return k % per; }
    unsigned bytes() const { return sizeof(T) * per + n; }
};

struct Big { double a[3]; };
struct P { double a, b, c, d, e; };

int main() {
    Box<char> c;
    Box<int> i;
    Box<Big> b;
    b.n = 1;
    printf("%u %u %u %u %u %u %u %u %u\n", c.slots(130), i.slots(130), b.slots(130), c.last(130), i.last(130), b.last(130), c.bytes(), i.bytes(), b.bytes());
    std::deque<int> a;
    for (int k = 0; k < 1000; k++) a.push_back(k);
    for (int k = 0; k < 300; k++) a.push_front(-k);
    long s = 0;
    for (size_t k = 0; k < a.size(); k++) s += a[k];
    for (int k = 0; k < 700; k++) a.pop_back();
    std::deque<P> d;
    for (int k = 0; k < 50; k++) { P p = { k * 1.0, 0, 0, 0, k * 2.0 }; d.push_back(p); }
    for (int k = 0; k < 20; k++) d.pop_front();
    double t = 0;
    for (size_t k = 0; k < d.size(); k++) t += d[k].a + d[k].e;
    printf("%ld %d %d %d %g %d\n", s, (int)a.size(), a.front(), a.back(), t, (int)d.size());
    return 0;
}
