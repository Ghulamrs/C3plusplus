#include <cstdio>
#include <vector>
static int made, gone;
struct Tmp {
    std::vector<int> values;
    Tmp() { made++; values.push_back(5); values.push_back(6); }
    Tmp(const Tmp &o) : values(o.values) { made++; }
    ~Tmp() { gone++; }
    const std::vector<int> &get() const { return values; }
};
struct Src { Tmp t; Tmp make() const { return Tmp(); } std::vector<int> values; static std::vector<int> all; };
std::vector<int> Src::all;
template <class R> int fromCall(const R &r) {
    int s = 0;
    for (int x : r.make().values) s += x;
    for (int x : r.t.get()) s += x * 10;
    return s;
}
template <class R> int fromStatic(const R &r) {
    int s = 0;
    for (int x : R::all) s += x;
    for (int x : r.all) s += x;
    for (int x : (r).values) s += x * 3;
    return s;
}
template <class R> int brk(const R &r, int stop) {
    int s = 0;
    for (const int &x : r.values) { if (x == stop) break; if (x & 1) continue; s += x; }
    return s;
}
int main() {
    Src s;
    s.values.push_back(2); s.values.push_back(3); s.values.push_back(4); s.values.push_back(8);
    Src::all.push_back(7);
    int a = fromCall(s);
    std::printf("%d m%d g%d\n", a, made, gone);
    std::printf("%d %d\n", fromStatic(s), brk(s, 8));
    return 0;
}
