#include <cstdio>
struct Id { int n; Id() : n(0) {} Id(int k, int j = 3) : n(k + j) {} };
template <class T> struct Slot {
    Id id_; T held_;
    void set(const T &v, int n) { held_ = v; id_ = Id(n); }
};
int main() { Slot<int> a; a.set(4, 9); std::printf("%d\n", a.id_.n); return 0; }
