// `static T z;` whose constructor takes only default arguments; refused, "outside the SSA lowering: a static local built with default arguments".
#include <cstdio>
struct T { int v; T(int k = 3, int j = 4); };
T::T(int k, int j) : v(k + j) {}
int main() {
    static T z;
    std::printf("%d\n", z.v);
    return 0;
}
