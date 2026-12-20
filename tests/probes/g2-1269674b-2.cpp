#include <cstdio>
static int copies, dtors;
struct Val {
    long long v;
    Val(long long x) : v(x) {}
    Val(const Val &o) : v(o.v) { copies++; }
    ~Val() { dtors++; }
};
struct Box { Val val; double d; char c; Box() : val(5), d(2.5), c('x') {} };
struct Conv {
    template <class T> Val asVal(const T &t) const { return Val(t.v * 2); }
    template <class T> T same(T t) const { return t; }
    template <class T> long long take(T t) const { return (long long)t; }
    template <class T> long long takeVal(Val v, const T &t) const { return v.v + (long long)t; }
    template <class R> long long run(const R &r) const {
        Val a = asVal(r.val);
        long long s = a.v;
        s += take(r.d) + take(r.c) + take(r.val.v);
        s += same(r.d) > 2 ? 1000 : 0;
        s += takeVal(r.val, r.c);
        s += same(r.val).v;
        return s;
    }
};
int main() {
    Box b;
    Conv c;
    long long s = c.run(b);
    std::printf("%lld c%d d%d\n", s, copies, dtors);
    return 0;
}
