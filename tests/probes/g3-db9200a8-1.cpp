#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>
struct Bag { std::vector<int> vals; std::vector<std::string> names; std::map<int, double> table; std::set<long long> ids; int arr[3]; std::vector<std::vector<int> > nested; };
struct Outer { Bag bag; const Bag *ptr; };
struct Sum {
    int scale;
    template <class R> int over(const R &r) const { int total = 0; for (const int &x : r.vals) total += x * scale; return total; }
    template <class R> int byValue(const R &r) const { int total = 0; for (int x : r.vals) total += x + scale; return total; }
    template <class R> int autoRef(const R &r) const { int total = 0; for (const auto &x : r.vals) total += x; for (auto x : r.arr) total += x * 100; return total; }
    template <class R> void mutate(R &r) const { for (int &x : r.vals) x *= scale; for (auto &s : r.names) s += "!"; for (int &a : r.arr) a++; }
    template <class R> int strs(const R &r) const { int n = 0; for (const std::string &s : r.names) n += (int)s.size(); for (const auto &s : r.names) n += s.empty() ? 100 : 1; return n; }
    template <class R> double pairs(const R &r) const { double d = 0; for (const std::pair<const int, double> &p : r.table) d += p.first * p.second; for (long long i : r.ids) d += (double)i; return d; }
    template <class R> int deep(const R &r) const { int t = 0; for (const int &x : r.bag.vals) t += x; for (const int &x : r.ptr->vals) t += x * 1000; return t; }
    template <class R> int nest(const R &r) const { int t = 0; for (const std::vector<int> &v : r.nested) for (int x : v) t = t * 10 + x; return t; }
    template <class R> int brk(const R &r) const { int t = 0; for (const int &x : r.vals) { if (x == 5) continue; if (x > 8) break; t += x; } return t; }
    template <class R> long conv(const R &r) const { long t = 0; for (long x : r.vals) t += x; for (double d : r.vals) t += (long)(d * 2.5); return t; }
};
int main() {
    Bag b; b.vals.push_back(2); b.vals.push_back(5); b.vals.push_back(7); b.names.push_back("ab"); b.names.push_back(""); b.table[2] = 1.5; b.table[4] = 0.25; b.ids.insert(1LL << 33); b.arr[0] = 1; b.arr[1] = 2; b.arr[2] = 3;
    b.nested.push_back(std::vector<int>(2, 3)); b.nested.push_back(std::vector<int>(1, 4));
    Outer o; o.bag = b; o.bag.vals.push_back(9); o.ptr = &b; Sum s; s.scale = 3; const Bag &cb = b;
    int r0 = s.over(b), r1 = s.byValue(cb), r2 = s.autoRef(b), r3 = s.strs(b); double r4 = s.pairs(cb); int r5 = s.deep(o), r6 = s.nest(b), r7 = s.brk(o.bag); long r8 = s.conv(b);
    s.mutate(b);
    std::printf("%d %d %d %d %g %d %d %d %ld | %d %d %s %d\n", r0, r1, r2, r3, r4, r5, r6, r7, r8, b.vals[2], b.arr[2], b.names[0].c_str(), s.over(cb));
    return 0;
}
