#include <cstdio>
#include <memory>
#include <string>
#include <vector>
int evals = 0, made = 0, gone = 0;
static int next() { return ++evals; }
struct Tr { int v; Tr(int x = 0) : v(x) { ++made; } Tr(const Tr &o) : v(o.v) { ++made; } ~Tr() { ++gone; } };
template <class T, class... A> std::unique_ptr<T> make_owned(A &&...args) { return std::unique_ptr<T>(new T(args...)); }
struct Slot {
    std::string name; int offset; int serial; Tr tr;
    Slot(std::string name = std::string("ab"), int offset = 7, int serial = next(), Tr tr = Tr(5)) : name(name), offset(offset), serial(serial), tr(tr) {}
};
struct Wide {
    long long a; double b; char c;
    Wide(long long a = 1LL << 40, double b = 2.5, char c = 'q', const char *s = "lit") : a(a + s[0]), b(b), c(c) {}
};
int main() {
    {
        std::vector<Slot> v;
        v.resize(3);
        v.push_back(Slot("x", 4));
        std::unique_ptr<Slot> p = make_owned<Slot>();
        std::unique_ptr<Slot> q = make_owned<Slot>(std::string("q"));
        std::vector<Wide> w;
        w.resize(2);
        std::unique_ptr<Wide> pw = make_owned<Wide>();
        std::printf("%d %d %d %d %d %d %d %d\n", (int)v.size(), v[1].offset, v[3].offset, (int)v[0].name.size(), p->offset, p->serial - v[0].serial, q->tr.v, evals);
        std::printf("%lld %.1f %c %lld\n", w[1].a, w[0].b, w[1].c, pw->a);
    }
    std::printf("live=%d\n", made - gone);
    return 0;
}
