#include <unordered_map>
#include <string>
#include <cstdio>
struct Pt { int x, y; };
template <class T> struct Cursor {
    T *p;
    explicit Cursor(T *q) : p(q) {}
    T *operator->() const { return p; }
};
template <class T> struct Box {
    T v[2];
    Cursor<T> at(int i) { return Cursor<T>(&v[i]); }
    int sumX() { Cursor<T> c = at(0); return c->x + at(1)->x; }
    int lastY() { const Cursor<T> c = at(1); return c->y; }
};
int main() {
    Box<Pt> b = { { { 3, 4 }, { 5, 6 } } };
    std::unordered_map<int, std::string> w;
    w[2] = "abc";
    w[2] += "d";
    const std::unordered_map<int, std::string> &cw = w;
    printf("%d %d %d %d\n", b.sumX(), b.lastY(), (int)w[2].size(), (int)cw.at(2).size());
    return 0;
}
