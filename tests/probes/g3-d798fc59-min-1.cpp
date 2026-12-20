#include <cstdio>
template <class I> struct wrap { I i; wrap(I x) : i(x) {} };
struct Holder {
    typedef ::wrap<int> W;
    int f(int k) { return W(k).i; }
};
int main() { Holder h; std::printf("%d\n", h.f(3)); return 0; }
