// A class member passed by reference to a local's constructor, `lock_guard<mutex> h(this->m_)`, as __atomic_integral's fetch_add.
#include <atomic>
#include <cstdio>

struct Gate {
    int opened;
    Gate() : opened(0) {}
};
struct Hold {
    Gate &g;
    explicit Hold(Gate &x) : g(x) { g.opened++; }
    ~Hold() { g.opened += 10; }
};
struct Look {
    int seen;
    explicit Look(const Gate &x) : seen(x.opened) {}
};
template <class T> struct Base {
    Gate m_;
    T v_;
    Base() : v_() {}
};
template <class T> struct Counter : Base<T> {
    Gate own_;
    T add(T d) { Hold h(this->m_); T w = this->v_; this->v_ = w + d; return w; }
    int peek() const { Look l(own_); return l.seen; }
    void tick() { Hold h(own_); }
};

int main() {
    Counter<int> c;
    c.add(3);
    c.add(4);
    c.tick();
    Counter<long long> d;
    d.add(9);
    std::atomic<int> a(3);
    a.fetch_add(4);
    a.fetch_sub(1);
    std::printf("%d %d %d %lld %d\n", c.v_, c.m_.opened, c.peek(), d.v_, a.load());
    return 0;
}
