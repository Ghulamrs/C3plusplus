#include <cstdio>
struct It { int p; It(int x = 0) : p(x) {} };
struct DIt { int p; DIt(const It &i) : p(i.p + 200) {} DIt(const DIt &o) : p(o.p) {} ~DIt() {} };
template <class K> struct Tab {
    K base;
    int eraseD(DIt at) { return at.p + base; }
};
template <class K> struct Map {
    Tab<K> t_;
    int eraseD(It at) { return t_.eraseD(DIt(at)); }
};
int main() {
    Map<int> m; m.t_.base = 1;
    It j(7);
    std::printf("%d\n", m.eraseD(j));
    return 0;
}
