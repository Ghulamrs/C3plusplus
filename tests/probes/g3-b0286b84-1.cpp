#include <cstdio>
#include <memory>
#include <string>
#include <vector>
int made = 0, cp = 0, mv = 0, gone = 0;
struct Obj {
    int v;
    Obj() : v(1) { made++; }
    explicit Obj(int x) : v(x) { made++; }
    Obj(int x, int y) : v(x * y) { made++; }
    Obj(const Obj &o) : v(o.v + 100) { cp++; }
    Obj(Obj &&o) : v(o.v + 1000) { o.v = -1; mv++; }
    ~Obj() { gone++; }
};
struct Conv { int v; template <class T> explicit Conv(T t) : v((int)t + 1) {} Conv(const Conv &o) : v(o.v) {} };
int main() {
    int r[9];
    {
        Obj l; const Obj cl(5);
        std::shared_ptr<Obj> a = std::make_shared<Obj>(), b = std::make_shared<Obj>(7), c = std::make_shared<Obj>(3, 4);
        std::shared_ptr<Obj> d = std::make_shared<Obj>(l), e = std::make_shared<Obj>(cl), f = std::make_shared<Obj>(std::move(l)), g = std::make_shared<Obj>(Obj(9));
        std::shared_ptr<Conv> h = std::make_shared<Conv>(2.5), i = std::make_shared<Conv>('a'), j = std::make_shared<Conv>(*h);
        std::shared_ptr<std::string> s = std::make_shared<std::string>("abc"), s2 = std::make_shared<std::string>(*s), s3 = std::make_shared<std::string>(3, 'x');
        std::shared_ptr<std::vector<int> > v = std::make_shared<std::vector<int> >(4, 2);
        std::shared_ptr<long long> n = std::make_shared<long long>(5), z = std::make_shared<long long>();
        r[0] = a->v; r[1] = b->v; r[2] = c->v; r[3] = d->v; r[4] = e->v; r[5] = f->v; r[6] = g->v; r[7] = h->v * 1000 + i->v * 10 + j->v; r[8] = (int)(s->size() + s2->size() + s3->size() + v->size() + *n + *z) + l.v;
    }
    for (int k = 0; k < 9; k++) std::printf("%d ", r[k]);
    std::printf("\n%d %d %d %d\n", made, cp, mv, gone);
    return 0;
}
