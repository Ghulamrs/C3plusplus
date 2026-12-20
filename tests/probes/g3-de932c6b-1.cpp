#include <cstdio>
#include <map>
#include <set>
int built = 0, gone = 0;
struct Plain { bool operator()(int a, int b) const { return a > b; } };
struct WithCtor { WithCtor() { built++; } bool operator()(int a, int b) const { return a > b; } };
struct WithDtor { ~WithDtor() { gone++; } bool operator()(int a, int b) const { return a > b; } };
struct Base { bool operator()(int a, int b) const { return a > b; } };
struct Derived : Base {};
struct Virt { virtual ~Virt() {} virtual bool less(int a, int b) const { return a > b; } bool operator()(int a, int b) const { return less(a, b); } };
struct Stat { static int bias; typedef int T; enum { K = 2 }; bool operator()(int a, int b) const { return a * K + bias > b * K + bias; } };
int Stat::bias = 5;
template <class C> int ordered() {
    std::map<int, int, C> m;
    for (int i = 0; i < 6; i++) m[i * 7 % 6] = i;
    std::set<int, C> s;
    for (int i = 0; i < 6; i++) s.insert(i * 5 % 6);
    int r = 0;
    for (typename std::map<int, int, C>::iterator i = m.begin(); i != m.end(); ++i) r = r * 10 + i->first;
    return r * 10 + *s.begin() + (s.find(3) != s.end()) + (m.count(9) == 0);
}
int main() {
    int a = ordered<Plain>(), b = ordered<WithCtor>(), c = ordered<WithDtor>(), d = ordered<Derived>(), e = ordered<Virt>(), f = ordered<Stat>();
    std::printf("%d %d %d %d %d %d\n", a, b, c, d, e, f);
    std::printf("%d %d\n", built > 0, built == 0 || gone > 0);
    return 0;
}
