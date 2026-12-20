#include <cstdio>
#include <vector>
#include <string>
#include <set>
#include <map>
#include <initializer_list>
struct Triv { int a; int b; };
static int copies;
struct Cp { int v; Cp(int x) : v(x) {} Cp(const Cp &o) : v(o.v) { copies++; } };
template <class T> struct Bag {
    T d[4]; int n;
    Bag() : n(0) {}
    Bag &operator=(std::initializer_list<T> l) { n = 0; for (const T *p = l.begin(); p != l.end(); ++p) d[n++] = *p; return *this; }
};
template <class V, class T> int assign3(V &v, T a, T b, T c) { v = { a, b, c }; return (int)v.size(); }
int main() {
    std::vector<int> v;
    v = { 1, 2, 3 };
    v = { 4 };
    std::vector<double> d; d = { 1.5, 2.5 };
    std::vector<std::string> s; s = { "a", "bc", std::string("def") };
    Triv t1 = { 1, 2 }, t2 = { 3, 4 };
    std::vector<Triv> t; t = { t1, t2, t1 };
    std::vector<Cp> c; c = { Cp(1), Cp(2) };
    int cc = 0;
    std::vector<long long> ll; ll = { 1LL << 40, 2 };
    std::vector<int> e(3); e = {};
    std::vector<int> init = { 7, 8, 9 };
    std::vector<int> init2{ 5, 6 };
    Bag<int> b; b = { 9, 8, 7 };
    Bag<long> bt; bt = { 5L, 6L };
    std::set<int> st; st.insert(3); st.insert(1); st.insert(2);
    std::vector<char> ch;
    int a3 = assign3(ch, 'x', 'y', 'z') + assign3(d, 0.5, 1.5, 2.5) * 10;
    std::printf("%d %d %g %d %s %d %d %d c%d %lld %d %d %d %d %d %d %d %c %g\n", (int)v.size(), v[0], d[1] + d[2], (int)s.size(), s[2].c_str(), t[1].b + t[2].a, (int)c.size(), c[1].v,
                cc, ll[0], (int)e.size(), init[2], init2[1], b.n * 10 + b.d[2], (int)bt.d[1], (int)st.size(), a3, ch[1], d[0]);
    return 0;
}
