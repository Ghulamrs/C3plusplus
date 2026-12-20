#include <cstdio>
#include <vector>
#include <map>
#include <string>
struct Range {
    int lo, hi;
    struct It { int v; int operator*() const { return v; } It &operator++() { ++v; return *this; } bool operator!=(const It &o) const { return v != o.v; } };
    It begin() const { return It{lo}; }
    It end() const { return It{hi}; }
};
struct Arr { int n; int d[5]; };
int *begin(Arr &a) { return a.d; }
int *end(Arr &a) { return a.d + a.n; }
struct W { Range r; Arr a; std::map<int, std::string> m; std::vector<std::vector<int> > vv; };
template <class T> int user(T &w) {
    int s = 0;
    for (int x : w.r) s += x;
    for (int &x : w.a) { x += 1; s += x; }
    return s;
}
template <class T> int maps(const T &w) {
    int s = 0;
    for (const auto &kv : w.m) s += kv.first * (int)kv.second.size();
    for (const std::vector<int> &row : w.vv)
        for (int x : row) s += x;
    return s;
}
template <class T> struct Sum {
    T *w;
    int go() const { int s = 0; for (int x : w->r) s += x; for (const auto &row : w->vv) s += (int)row.size(); return s; }
    template <class U> int with(const U &u) const { int s = 0; for (int x : u.r) s += x; for (int x : w->r) s -= x; return s; }
};
int main() {
    W w; w.r.lo = 3; w.r.hi = 7; w.a.n = 3; for (int i = 0; i < 5; i++) w.a.d[i] = i * 10;
    w.m[2] = "xy"; w.m[5] = "abc";
    w.vv.push_back(std::vector<int>(2, 4)); w.vv.push_back(std::vector<int>(3, 1));
    Sum<W> s; s.w = &w;
    W w2 = w; w2.r.hi = 9;
    std::printf("%d %d %d %d\n", user(w), maps(w), s.go(), s.with(w2));
    return 0;
}
