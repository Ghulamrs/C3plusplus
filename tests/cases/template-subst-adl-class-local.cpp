#include <cstdio>
#include <string>
#include <vector>
namespace q {
struct Control { bool ends = false; std::string target; };
template <class E> int count(const std::vector<E> &s) {
    int n = 0;
    for (std::size_t k = 0; k < s.size(); ++k) {
        const Control c = controlOf(s[k].ins);
        if (c.ends) n += 1 + static_cast<int>(c.target.size());
    }
    return n;
}
struct Ins { int op = 0; };
struct Entry { Ins ins; };
Control controlOf(const Ins &i) { Control c; c.ends = i.op > 0; if (i.op == 2) c.target = "L12"; return c; }
}
int main() {
    std::vector<q::Entry> v(4);
    v[0].ins.op = 2; v[1].ins.op = 1;
    std::printf("%d\n", q::count(v));
}
