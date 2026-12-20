#include <map>
#include <memory>
#include <cstdio>
#include <utility>

struct Leaf { const char *t = nullptr; long long i = 0; long double d = 0; };
typedef std::map<int, Leaf> Obj;

static std::shared_ptr<Obj> keep(Obj whole) { return std::make_shared<Obj>(std::move(whole)); }

int main() {
    Obj w;
    w[4].i = 9;
    w[6].i = 2;
    std::shared_ptr<Obj> p = keep(w);
    std::printf("%d %lld %lld %d\n", static_cast<int>(p->size()), (*p)[4].i, (*p)[6].i, static_cast<int>(w.size()));
    return 0;
}
