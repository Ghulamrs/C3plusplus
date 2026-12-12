#include <cstdio>

struct Pt {
    int x, y;
};

template <class A, class B> struct Duo {
    A first;
    B second;
};

template <class A, class B> struct Store {
    Duo<A, B> d;
    Duo<A, B> &get() { return d; }
};

template <class T> struct Holder {
    Store<int, T> store;
    T &value() { return store.get().second; }
};

int main() {
    Holder<Pt> h;
    h.store.d.second.x = 3;
    h.store.d.second.y = 4;
    h.value().x += 10;
    std::printf("%d %d\n", h.value().x, h.value().y);
}
