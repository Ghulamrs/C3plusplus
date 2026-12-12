#include <cstdio>
#include <utility>

template <class T> struct Mark {
    const T *at;
    const T *end;
    Mark(const T *a, const T *e) : at(a), end(e) {}
    const T *spot() const { return at; }
};

template <class T> struct Span {
    T items[3];
    Mark<T> last() const { return Mark<T>(items + 3, items + 3); }
};

template <class T> struct Ring {
    typedef Mark<T> iterator;
    Span<T> span;
    std::pair<iterator, bool> place(int i) {
        bool ok = i < 3;
        const T *n = span.items + i;
        return std::pair<iterator, bool>(iterator(n, span.last().spot()), ok);
    }
};

int main() {
    Ring<int> r;
    r.span.items[1] = 7;
    std::pair<Mark<int>, bool> p = r.place(1);
    std::printf("%d %d %d\n", *p.first.at, int(p.first.end - p.first.at), p.second);
}
