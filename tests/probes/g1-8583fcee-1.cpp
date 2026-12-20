#include <cstdio>
#include <string>
#include <vector>
namespace q {
struct Flag { int v; operator bool() const { return v > 1; } operator int() const { return v * 3; } };
struct Fn { int k; int operator()(int x) const { return x * k; } };
struct Ptr { int *p; int *operator->() const { return p; } int &operator*() const { return *p; } };
struct Holder { int x; };
struct Arrow { Holder *h; Holder *operator->() const { return h; } };
struct Idx { int a[3]; int operator[](int i) const { return a[i] + 1; } };
template <class E> int conv(std::vector<E> &s) {
    int n = 0;
    for (std::size_t j = 0; j < s.size(); ++j) { if (s[j].flag) n += 10; int x = s[j].flag; n += x + static_cast<int>(s[j].flag); }
    return n;
}
template <class E> int called(std::vector<E> &s) {
    int n = 0;
    for (std::size_t j = 0; j < s.size(); ++j) n += s[j].fn(static_cast<int>(j) + 1);
    return n;
}
template <class E> int arrow(std::vector<E> &s) {
    int n = 0;
    for (std::size_t j = 0; j < s.size(); ++j) n += s[j].arrow->x + *s[j].ptr;
    return n;
}
template <class E> int sub(std::vector<E> &s) {
    int n = 0;
    for (std::size_t j = 0; j < s.size(); ++j) n += s[j].idx[1] + s[j].label[0] + (s[j].flag ? 1 : 2) + (s[j].flag && j > 0) + !s[j].flag;
    return n;
}
template <class E> int addr(std::vector<E> &s) {
    int n = 0;
    for (std::size_t j = 0; j < s.size(); ++j) { const std::string *p = &s[j].label; n += static_cast<int>(p->size()); }
    return n;
}
struct Entry { Flag flag; Fn fn; Ptr ptr; Arrow arrow; Idx idx; std::string label; };
}
int main() {
    int cell = 5; q::Holder h = { 40 };
    std::vector<q::Entry> v(4);
    for (int i = 0; i < 4; ++i) {
        v[i].flag.v = i; v[i].fn.k = i + 2; v[i].ptr.p = &cell; v[i].arrow.h = &h;
        v[i].idx.a[1] = i * 7; v[i].label = std::string(i + 1, 'a' + i);
    }
    std::printf("%d %d %d %d %d\n", q::conv(v), q::called(v), q::arrow(v), q::sub(v), q::addr(v));
    return 0;
}
