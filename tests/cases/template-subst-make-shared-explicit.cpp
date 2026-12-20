#include <map>
#include <memory>
#include <cstdio>
#include <utility>

typedef std::map<int, long> Obj;

int main() {
    std::shared_ptr<Obj> a = std::make_shared<Obj>();
    (*a)[1] = 10;
    Obj b;
    b[2] = 20;
    std::shared_ptr<Obj> c = std::make_shared<Obj>(b);
    std::shared_ptr<Obj> d = std::make_shared<Obj>(std::move(b));
    std::printf("%d %ld %d %ld\n", static_cast<int>(a->size()), (*c)[2], static_cast<int>(d->size()), (*d)[2]);
    return 0;
}
