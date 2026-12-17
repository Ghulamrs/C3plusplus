#include <cstdio>
#include <vector>

struct Id { unsigned v; };
struct Inst { int op; };

struct Fn {
    std::vector<Inst> insts;
    const Inst &inst(Id id) const { return insts[id.v]; }
};

struct Walker {
    Fn &f;
    int total;
    explicit Walker(Fn &fn) : f(fn), total(0) {}
    template <class Visit> void each(Visit visit) const {
        for (unsigned k = 0; k < f.insts.size(); k++) {
            const Id id = {k};
            visit(k, f.inst(id));
        }
    }
    void run() {
        each([&](unsigned k, const Inst &i) { total += static_cast<int>(k) * i.op; });
        each([&](unsigned, const Inst &i) { total += i.op; });
    }
};

int main() {
    Fn f;
    Inst a = {4}, b = {5}, c = {7};
    f.insts.push_back(a);
    f.insts.push_back(b);
    f.insts.push_back(c);
    Walker w(f);
    w.run();
    std::printf("%d\n", w.total);
    return 0;
}
