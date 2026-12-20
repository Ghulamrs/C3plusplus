#include <cstdio>
struct It { int p; It(int x = 0) : p(x) {} };
struct DIt { int p; DIt(const It &i) : p(i.p + 200) {} ~DIt() {} };
template <class K> struct Tab {
    K base;
    It eraseD(DIt at) { return It(at.p + base); }
};
template <class K> struct Map {
    Tab<K> t_;
    It eraseD(It at) { return t_.eraseD(DIt(at)); }
};
int main() {
    Map<int> m; m.t_.base = 1;
    It j(7);
    std::printf("%d\n", m.eraseD(j).p);
    return 0;
}
