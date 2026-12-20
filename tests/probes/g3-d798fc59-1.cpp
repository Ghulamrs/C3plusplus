#include <cstdio>
int copies = 0, dtors = 0;
namespace ns {
template <class I> struct rev {
    I it;
    explicit rev(I i) : it(i) {}
    int get() const { return it.v; }
};
template <class T> struct It {
    int v;
    It(int x) : v(x) {}
    It(const It &o) : v(o.v) { copies++; }
    ~It() { dtors++; }
};
template <class T> struct Box {
    typedef It<T> iterator;
    typedef ns::rev<iterator> rev;
    int n;
    Box(int k) : n(k) {}
    iterator end() { return iterator(n); }
    rev rbegin() { return rev(end()); }
    int last() { return rev(end()).get(); }
};
}
int main() {
    ns::Box<int> b(7);
    ns::Box<long long> c(9);
    ns::Box<int>::rev r = b.rbegin();
    std::printf("%d %d %d\n", r.get(), c.last(), c.rbegin().get());
    std::printf("%d %d\n", copies > 0, copies + 3 - dtors >= 0);
    return 0;
}
