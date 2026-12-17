#include <cstdio>
struct Pass { virtual ~Pass() {} int run() const { return 7; } };
struct Group { int n; Group(int k) : n(k) {} };
static Pass *kept;
static Group *held;
template <class T> int build(T k) {
    kept = new Pass();
    held = new Group(static_cast<int>(k));
    return kept->run() + held->n;
}
int main() {
    int r = build(3L);
    delete kept;
    delete held;
    std::printf("%d\n", r);
}
