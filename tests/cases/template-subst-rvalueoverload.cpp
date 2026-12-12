#include <cstdio>

template <class V> struct Store {
    int put(const V &, int *n) { return *n += 1; }
    int put(V &&, int *n) { return *n += 2; }
};

template <class T> struct Box {
    Store<T> store;
    int count;
    int add(const T &v) { return store.put(v, &count) * 10 + store.put(v, &count); }
};

int main() {
    Box<int> b;
    b.count = 0;
    std::printf("%d\n", b.add(4));
}
