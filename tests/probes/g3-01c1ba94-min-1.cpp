#include <cstdio>
#include <new>
template <class T> struct Vec {
    alignas(8) char raw[4 * 8];
    T *data() { return reinterpret_cast<T *>(raw); }
    template <class A> T &emplaceAt(int i, A a) { return *new (data() + i + 0) T(a); }
};
int main() {
    Vec<long> v;
    long &r = v.emplaceAt(2, 7);
    std::printf("%ld\n", r);
    return 0;
}
