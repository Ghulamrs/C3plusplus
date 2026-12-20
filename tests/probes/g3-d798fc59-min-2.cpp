#include <cstdio>
struct Q { int v; Q(int x) : v(x * 2) {} };
template <class T> struct Holder {
    T make(int k) { return T(k); }
};
int main() {
    Holder<Q> q;
    std::printf("%d\n", q.make(4).v);
    return 0;
}
