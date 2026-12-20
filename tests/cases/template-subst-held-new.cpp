#include <cstdio>
#include <memory>
struct Group { int n; Group(int k) : n(k) {} virtual ~Group() {} };
struct Five : Group { Five() : Group(5) {} };
template <class G> int own() {
    std::unique_ptr<Group> g(new G());
    return g.get()->n;
}
int main() { std::printf("%d\n", own<Five>()); }
