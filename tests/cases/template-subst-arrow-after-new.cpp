#include <cstdio>
#include <memory>
struct Group { int n; Group(int k) : n(k) {} virtual ~Group() {} };
struct Six : Group { Six() : Group(6) {} };
static std::unique_ptr<Group> first;
template <class G> int own() {
    std::unique_ptr<Group> g(new G());
    return g->n;
}
int main() { std::printf("%d\n", own<Six>()); }
