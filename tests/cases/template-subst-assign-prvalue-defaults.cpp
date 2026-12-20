// `id_ = Id(n);` under a binding, Id's constructor completing the call with a default argument: the prvalue is the read's,
// built whole, and its defaults go with it into the made body - a default that is itself a class temporary too.
#include <cstdio>

static int assigned;
struct Step {
    int by;
    Step(int b = 2) : by(b) {}
};
struct Id {
    int n;
    Id() : n(0) {}
    Id(int k, int j = 3, Step s = Step()) : n(k + j * s.by) {}
    Id &operator=(const Id &o) { n = o.n; assigned++; return *this; }
};

template <class T> struct Slot {
    Id id_;
    T held_;
    int set(const T &v, int n) {
        held_ = v;
        id_ = Id(n);
        const int first = id_.n;
        id_ = Id(n, n);
        return first * 100 + id_.n;
    }
};
template <class T> int once(T v, int n) {
    Id id;
    id = Id(n);
    return id.n + (int)v;
}

int main() {
    Slot<int> a;
    std::printf("%d %d %d\n", a.set(4, 9), once(1L, 5), assigned);
    return 0;
}
