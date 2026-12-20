#include <cstdio>

struct L {
    int r = 5;
    long w = 9;
    bool f = false;
    static L all() { L l; l.r = 7; l.w = 11; l.f = true; return l; }
};

struct B { bool leaves = false; L in; };

long sum(L l) { return l.r + l.w + (l.f ? 100 : 0); }

template <class T> struct S {
    T base;
    B blocks[3];
    long solve() {
        long t = 0;
        for (int b = 0; b < 3; b++) {
            L live = blocks[b].leaves ? L::all() : L();
            live.r += base;
            t += live.r + live.w + (live.f ? 100 : 0);
        }
        return t;
    }
    long flip(bool b) { L l = b ? L() : L::all(); return l.r + l.w + (l.f ? 100 : 0); }
    L give(bool b) { return b ? L::all() : L(); }
    long pass(bool b) { L l = b ? L() : L::all(); L m = b ? L::all() : l; return l.r + m.w; }
    long kept(bool b) { L k = L::all(); k.w = base; L l = b ? k : L(); return l.r + l.w + (l.f ? 100 : 0); }
};

int main() {
    S<int> s;
    s.base = 2;
    s.blocks[1].leaves = true;
    std::printf("%ld %ld %ld %ld %ld %ld %ld %ld\n", s.solve(), s.flip(true), s.flip(false), sum(s.give(true)), sum(s.give(false)),
                s.pass(true), s.pass(false), s.kept(true) + s.kept(false));
    return 0;
}
