#include <cstdio>
struct Raw { int a; int b; };
struct Wide { long long a; long long b; };
struct Cooked { long long sum; };
struct Cook {
    int bias;
    template <class R> void cook(const R &r, Cooked &out) const;
    template <class R> long long peek(const R &r) const;
    long long run(const Raw &r) const;
    long long runWide(const Wide &w) const { Cooked c; cook(w, c); return c.sum + peek(w); }
    template <class X> long long fromTemplate(const X &x) const { Cooked c; cook(x, c); return c.sum * 2; }
};
long long Cook::run(const Raw &r) const {
    Cooked c;
    cook(r, c);
    cook(r, c);
    return c.sum + peek(r);
}
long long early(const Cook &k, const Raw &r) { return k.fromTemplate(r) + k.peek(r); }
template <class R> void Cook::cook(const R &r, Cooked &out) const { out.sum = r.a + r.b + bias; }
template <class R> long long Cook::peek(const R &r) const { return r.a * 1000; }
long long late(const Cook &k, const Wide &w) { return k.fromTemplate(w) + k.peek(w); }
int main() {
    Cook k; k.bias = 4;
    Raw r; r.a = 2; r.b = 5;
    Wide w; w.a = 3000000000LL; w.b = 1;
    std::printf("%lld %lld %lld %lld\n", k.run(r), k.runWide(w), early(k, r), late(k, w));
    return 0;
}
