// R5: `true` and `false` passed to a class temporary in a made body - prvalues ([lex.bool]), as an integer literal is.
#include <cstdio>
#include <utility>
template <class T> struct Holder {
    typedef std::pair<T, bool> found;
    T a[2];
    found first() { return found(a[0], true); }
    found second() { return found(a[1], false); }
};
int main() {
    Holder<int> h = { { 7, 8 } };
    Holder<double> d = { { 1.5, 2.5 } };
    std::printf("%d %d %g %d\n", h.first().first, (int)h.first().second, d.second().first, (int)d.second().second);
    return 0;
}
