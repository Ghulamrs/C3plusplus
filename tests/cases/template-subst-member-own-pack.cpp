#include <cstdio>
#include <deque>
#include <string>
#include <vector>

struct Rec {
    Rec() : a(0), b(0) {}
    Rec(int x, long y) : a(x), b(y) {}
    int a;
    long b;
};

struct Named {
    Named(const std::string &n, const Rec *r, bool l) : name(n), rec(r), listed(l) {}
    std::string name;
    const Rec *rec;
    bool listed;
};

int main() {
    std::vector<Rec> v;
    v.emplace_back();
    v.emplace_back(3, 40L);
    std::vector<int> w;
    w.emplace_back(7);
    std::deque<Named> d;
    std::string n = "add";
    d.emplace_back(n, &v[1], true);
    std::printf("%d %d %ld %d %s %d %d\n", (int)v.size(), v[1].a, v[1].b, w[0], d.back().name.c_str(), d.back().rec->a, (int)d.back().listed);
    return 0;
}
