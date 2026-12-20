#include <cstdio>
#include <string>
#include <utility>
template <class F, class A> static int call(F f, A &&a) { return f(std::forward<A>(a)); }
static int byStr(const std::string &s) { return (int)s.size(); }
int main() {
    std::printf("%d\n", call(byStr, "four"));
    return 0;
}
