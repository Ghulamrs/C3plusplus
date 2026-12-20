#include <memory>
#include <cstdio>

struct Box {
    int v;
};

int main() {
    std::shared_ptr<Box> a(new Box());
    a->v = 4;
    std::shared_ptr<Box> b = a;
    std::shared_ptr<int> n(new int(9));
    std::shared_ptr<int> z(static_cast<int *>(0));
    std::printf("%d %ld %d %d\n", b->v, a.use_count(), *n, z ? 1 : 0);
    return 0;
}
