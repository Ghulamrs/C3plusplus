#include <cstdio>
#include <utility>

template <class T> struct Mark {
    const T *at;
    Mark(const T *a) : at(a) {}
    const T *spot() const { return at; }
};

template <class T> struct Span {
    T items[3];
    Mark<T> last() const { return Mark<T>(items + 3); }
};

template <class T> struct Ring {
    Span<T> span;
    std::pair<const T *, bool> place(int i) {
        bool ok = i < 3;
        return std::pair<const T *, bool>(span.last().spot(), ok);
    }
};

int main() {
    Ring<int> r;
    std::pair<const int *, bool> p = r.place(1);
    std::printf("%d %d\n", int(p.first - r.span.items), p.second);
}
