// `alignas(T)` on a class template's member, T a template parameter: the read takes no alignment of it, the class its own.
#include <cstdio>
#include <new>

template <class T> struct Slot {
    char tag;
    alignas(T) unsigned char buf[sizeof(T)];
    T *at() { return reinterpret_cast<T *>(buf); }
    int put(const T &v) {
        new (buf) T(v);
        return static_cast<int>(reinterpret_cast<char *>(buf) - &tag);
    }
};
struct Wide {
    long long a;
    double b;
};

int main() {
    Slot<int> i;
    Slot<Wide> w;
    Slot<char> c;
    Wide x = {3, 4.5};
    const int oi = i.put(7), ow = w.put(x), oc = c.put('q');
    std::printf("%d %d %d %d %d %d\n", oi, ow, oc, static_cast<int>(sizeof(Slot<Wide>)), static_cast<int>(alignof(Slot<int>)), *i.at());
    std::printf("%lld %.1f %c\n", w.at()->a, w.at()->b, *c.at());
    return 0;
}
