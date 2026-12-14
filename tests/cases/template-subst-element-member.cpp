#include <cstdio>
#include <vector>
struct Ent {
    enum Kind { Inst, Label } kind;
    bool dead;
    int w;
    int weight() const { return dead ? 0 : w; }
};
template <class E> struct Walk {
    int live(const std::vector<E> &s) const {
        int n = 0;
        for (std::size_t k = 0; k < s.size(); ++k) {
            if (s[k].kind != Ent::Inst || s[k].dead) continue;
            n += s[k].w;
        }
        return n;
    }
    int heavy(const std::vector<E> &s) const {
        int t = 0;
        for (std::size_t k = 0; k < s.size(); ++k) t += (s[k]).weight();
        return t;
    }
};
int main() {
    std::vector<Ent> v;
    Ent a = { Ent::Inst, false, 4 }, b = { Ent::Label, false, 9 }, c = { Ent::Inst, true, 7 }, d = { Ent::Inst, false, 5 };
    v.push_back(a); v.push_back(b); v.push_back(c); v.push_back(d);
    Walk<Ent> w;
    std::printf("%d %d\n", w.live(v), w.heavy(v));
}
