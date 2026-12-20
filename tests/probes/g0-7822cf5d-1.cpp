#include <cstdio>
#include <cstddef>
struct Wide { char c[40]; };
struct Odd { char c[3]; };
template <class T> class Chunks {
public:
    static const std::size_t per = sizeof(T) < 32 ? 64 / sizeof(T) : 2;
    static const int shift = sizeof(T) > 4 ? 3 : 1;
    enum { twice = sizeof(T) * 2, big = sizeof(T) > 8 };
    std::size_t bytes(std::size_t used) const { return used * per * sizeof(T); }
    std::size_t ptrs() const { return sizeof(T *) + sizeof(T[2]) + sizeof(Chunks<T>) + per; }
    int mix(int n) const { return (n << shift) + twice + big + (int)sizeof(T &) + (int)alignof(T); }
    template <class U> std::size_t both(U u) const { return sizeof(U) * 100 + sizeof(T) + per + sizeof(u); }
    int sw(int n) const { switch (n) { case twice: return 1; case shift: return 2; default: return (int)sizeof(T); } }
    T t;
};
template <class T> const std::size_t Chunks<T>::per;
template <class T> const int Chunks<T>::shift;
template <class T> void show() {
    Chunks<T> c;
    printf("%d %d %d %d %d %d %d\n", (int)c.bytes(3), (int)c.ptrs(), c.mix(5), (int)c.both('a'), (int)c.both(2.5), c.sw(1), c.sw((int)sizeof(T) * 2) + c.sw(3) * 10);
}
int main() {
    show<int>(); show<Wide>(); show<Odd>(); show<char>(); show<long long>(); show<double *>();
    return 0;
}
