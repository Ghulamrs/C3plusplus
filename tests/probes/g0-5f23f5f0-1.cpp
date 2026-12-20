#include <cstdio>
#include <vector>
#include <string>
#include <map>
#include <set>
#include <deque>
struct Span { int from, to; };
template <class T> struct Widths {
    T n;
    Widths() : n(0) {}
    void add(const std::vector<Span> &spans, T k) { for (const Span &s : spans) n += (s.to - s.from) * k; }
    void chars(const std::string &s, T k) { for (char c : s) n += (c - 'a') * k; }
    void mapped(const std::map<int, long> &m, T k) { for (const std::pair<const int, long> &kv : m) n += (T)(kv.first * kv.second) * k; }
    void sets(const std::set<short> &s) { for (short x : s) { n = n * 2 + x; } }
    void dq(std::deque<double> &d, T k) { for (double &x : d) { x += k; n += (T)x; } }
    template <class U> void mixed(const std::vector<U> &u, const std::vector<long long> &w) { for (const U &x : u) for (long long y : w) n += (T)(x * y); }
    void local(T k) { std::vector<T> tmp; tmp.push_back(k); tmp.push_back(k + 1); for (T &x : tmp) x *= 2; for (const T &x : tmp) n += x; }
    void strs(const std::vector<std::string> &v) { for (const std::string &s : v) n += (T)s.size(); }
};
template <class T> T scaled(const std::vector<int> &v, T k) { T n = 0; for (int x : v) n += x * k; return n; }
template <class T> T scaledNested(const std::vector<std::vector<int> > &v, T k) { T n = 0; for (const std::vector<int> &row : v) { for (int x : row) n += x * k; n += 1; } return n; }
template <class W> void run(const char *tag) {
    W w;
    std::vector<Span> spans; Span a = {1, 4}, b = {2, 7}; spans.push_back(a); spans.push_back(b);
    std::map<int, long> m; m[2] = 3; m[5] = 7; std::set<short> st; st.insert(3); st.insert(1);
    std::deque<double> dq; dq.push_back(0.5); dq.push_back(1.5);
    std::vector<char> u(2, 'b'); std::vector<long long> ww(2, 2); std::vector<std::string> ss(2, "four");
    w.add(spans, 2); w.chars("abd", 3); w.mapped(m, 1); w.sets(st); w.dq(dq, 1); w.mixed(u, ww); w.local(5); w.strs(ss);
    printf("%s %g %g\n", tag, (double)w.n, dq[1]);
}
int main() {
    run<Widths<int> >("int"); run<Widths<double> >("double"); run<Widths<long long> >("ll"); run<Widths<float> >("float");
    std::vector<int> v; v.push_back(1); v.push_back(2); v.push_back(4);
    std::vector<std::vector<int> > vv(2, v);
    printf("%d %g %lld %g %d\n", scaled(v, 3), scaled(v, 0.5), scaled(v, 1LL << 33) >> 30, scaledNested(vv, 0.25), scaledNested(vv, 2));
    return 0;
}
