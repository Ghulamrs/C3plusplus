#include <cstdio>
struct Group { int n; Group(int k) : n(k) {} void set(int k) { n = k; } };
struct Ptr { Group *p; Group *operator->() const { return p; } };
template <class T> int reset(T k) {
    Group h(1);
    Ptr q = { &h };
    q->set(static_cast<int>(k));
    return h.n;
}
int main() { std::printf("%d\n", reset(8L)); }
