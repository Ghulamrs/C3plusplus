#include <cstdio>
#include <deque>
#include <set>
#include <string>
#include <vector>
enum Color { Red = 1, Green = 5 };
int main() {
    const char text[] = "ab\xf0"; const signed char sc[] = { -3, 100 }; const unsigned char uc[] = { 250, 3 }; const int nums[] = { 300, -2, 70000 };
    const double ds[] = { 1.9, -3.5, 3e9 }; const float fs[] = { 0.5f, 16777216.0f }; const short ss[] = { -4, 5 }; const long long ll[] = { 1LL << 40, -1 }; const bool bs[] = { true, false }; const Color cs[] = { Green, Red };
    const unsigned us[] = { 4000000000u, 1 };
    std::vector<unsigned char> v(text, text + 3); std::vector<long> w(nums, nums + 3); std::vector<long long> x(ds, ds + 3); std::vector<double> y(nums, nums + 3); std::vector<short> z(nums, nums + 3);
    std::vector<int> a(sc, sc + 2), b(uc, uc + 2), c(cs, cs + 2), d(bs, bs + 2), e(text, text + 3); std::vector<float> f(ll, ll + 2); std::vector<double> g(fs, fs + 2); std::vector<unsigned> h(ss, ss + 2);
    std::vector<long long> i(us, us + 2); std::vector<bool> j(nums, nums + 3); std::vector<char> k(nums, nums + 1); std::vector<unsigned long long> l(ll, ll + 2);
    std::deque<long> dq; dq.push_back(ss[0]); dq.push_back(ss[1]); std::set<double> st(nums, nums + 3); std::string str(text, text + 2); std::vector<std::string> vs(1, "q");
    std::vector<int> fromv(y.begin(), y.end()); std::vector<double> fromd(dq.begin(), dq.end()); std::vector<long long> froms(st.begin(), st.end());
    w.assign(ss, ss + 2); x.insert(x.begin(), nums, nums + 2);
    std::printf("%d %d %ld %ld %lld %lld %lld %g %d %d %d %d %d %d %d %d\n", (int)v[2], (int)v.size(), w[0], w[1], x[0], x[2], x[4], y[2], (int)z[2], a[0], b[0], c[0], d[0], e[2], (int)e.size(), (int)x.size());
    std::printf("%g %g %g %u %lld %d%d%d %d %llu %ld %g %s %d %g %lld\n", (double)f[0], g[1], g[0], h[0], i[0], (int)j[0], (int)j[1], (int)j[2], (int)k[0], l[1], dq[0], *st.begin(), str.c_str(), fromv[2], fromd[0], froms[2]);
    return 0;
}
