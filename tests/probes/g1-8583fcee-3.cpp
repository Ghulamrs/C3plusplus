#include <cstdio>
#include <string>
#include <vector>
namespace q {
struct Control { bool ends = false; std::string target; };
template <class E> int count(std::vector<E> &s) {
    int n = 0;
    for (std::size_t k = 0; k < s.size(); ++k) {
        E &en = s[k];
        const Control c = controlOf(en.ins);
        if (!c.ends) continue;
        for (std::size_t j = k + 1; j < s.size(); ++j) {
            if (s[j].label != c.target) n++;
            if (s[j].label < c.target) n += 10;
            if ((s[j].label + c.target).size() > 2) n += 100;
            if (s[j].label == "L") n += 1000;
            if ("L" == s[j].label) n += 10000;
            if (controlOf(s[j].ins).target == controlOf(en.ins).target) n += 100000;
        }
        s[k].label = c.target;
        s[k].label += c.target;
        en.label = s[0].label + "z";
    }
    return n + static_cast<int>(s[0].label.size());
}
struct Ins { int op = 0; };
struct Entry { std::string label; int kind = 0; Ins ins; };
Control controlOf(const Ins &i) { Control c; c.ends = i.op > 0; if (i.op == 2) c.target = "L"; return c; }
}
int main() {
    std::vector<q::Entry> v(4);
    v[0].ins.op = 2; v[1].ins.op = 1;
    v[2].label = v[3].label = "L";
    v[2].kind = v[3].kind = 1;
    std::printf("%d %s %s\n", q::count(v), v[0].label.c_str(), v[1].label.c_str());
    return 0;
}
