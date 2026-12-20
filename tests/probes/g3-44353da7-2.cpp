#include <cstdio>
#include <cstdlib>
int dt = 0;
struct D { int v; ~D() { dt += v; } };
struct P { int v; };
template <class T> struct Slot {
    T *buf; int n;
    Slot(T *b) : buf(b), n(0) {}
    T &back() { return buf[n - 1]; }
    const T &cback() const { return buf[n - 1]; }
    T *ptr() { return buf + n - 1; }
    T val() { return buf[n - 1]; }
    void add() { n++; }
    void pop() { back().~T(); n--; }
    void popPtr() { ptr()->~T(); n--; }
    void popDeref() { (*ptr()).~T(); n--; }
    void popIdx() { buf[n - 1].~T(); n--; }
    void popThis() { this->back().~T(); n--; }
    void popC() { cback().~T(); n--; }
};
template <class T> int run(T *b) {
    Slot<T> s(b);
    for (int i = 0; i < 6; i++) s.add();
    s.pop(); s.popPtr(); s.popDeref(); s.popIdx(); s.popThis(); s.popC();
    return s.n;
}
int main() {
    int i[6] = { 1, 2, 3, 4, 5, 6 }; double d[6] = { 0 }; char *p[6] = { 0 }; P q[6]; long long l[6] = { 0 };
    D *o = static_cast<D *>(std::malloc(sizeof(D) * 6));
    for (int k = 0; k < 6; k++) o[k].v = 1 << k;
    int a = run(i), b = run(d), c = run(p), e = run(q), f = run(l), g = run(o);
    std::free(o);
    std::printf("%d %d %d %d %d %d %d %d\n", a, b, c, e, f, g, dt, i[5]);
    return 0;
}
