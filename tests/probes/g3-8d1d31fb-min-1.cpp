#include <cstdio>
#include <memory>
int main() {
    std::shared_ptr<int> n(static_cast<int *>(0));
    std::printf("%ld\n", n.use_count());
    return 0;
}
