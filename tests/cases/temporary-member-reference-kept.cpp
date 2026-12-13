#include <cstdio>
#include <vector>

struct V { int n; };
struct W {
    V l;
    std::vector<int> items;
    W(int k) { l.n = k; for (int i = 0; i < k; i++) items.push_back(i); }
    ~W() { std::printf("~W %d\n", l.n); }
};
struct O { W w; O() : w(3) {} };

W make(int k) { return W(k); }

int main() {
    {
        const V &r = W(5).l;
        const int &n = W(6).l.n;
        const V &deep = O().w.l;
        const V &called = make(7).l;
        std::printf("%d %d %d %d\n", r.n, n, deep.n, called.n);
    }
    int s = 0;
    for (int x : W(4).items) s += x;
    std::printf("%d\n", s);
}
