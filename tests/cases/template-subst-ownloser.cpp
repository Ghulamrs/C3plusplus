// A dependent-name call of a member whose losing overload takes its own class, which a converting constructor makes from the
// argument (string:305's insert(n, s) beside insert(p, c)): the exact candidate wins, no temporary (Templates::takesOwnClass).
#include <cstdio>

template <class T> struct Str {
    int n_;
    static int made;
    Str(const T *p) : n_(*p) { made++; }
    Str(const Str &o) : n_(o.n_) { made++; }
    ~Str() { made += 10; }
    int put(int k, const Str &s) { n_ += k + s.n_; return 1; }
    int put(int k, const T *p) { n_ += k + *p; return 2; }
    int both(int k, const T *p) { return put(k, p) + put(k + 1, p); }
    int own(int k, const T *p) { return put(k, Str(p)); }
};
template <class T> int Str<T>::made = 0;

int main() {
    const char a[] = "\x03";
    Str<char> s(a);
    int r = s.both(4, a);
    std::printf("%d %d %d\n", r, s.n_, Str<char>::made);
    r = s.own(2, a);
    std::printf("%d %d %d\n", r, s.n_, Str<char>::made);
    return 0;
}
