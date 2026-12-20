#include <cstdio>
#include <vector>
#include <string>
static int copies;
struct Item {
    int v;
    Item(int x) : v(x) {}
    Item(const Item &o) : v(o.v) { copies++; }
};
struct Bag { std::vector<Item> items; std::vector<std::string> names; int raw[4]; };
struct Holder { Bag bag; Bag *pb; };
template <class R> int byRef(R &r) {
    for (Item &x : r.items) x.v *= 2;
    int s = 0;
    for (auto &x : r.items) s += x.v;
    for (const auto &n : r.names) s += (int)n.size();
    return s;
}
template <class R> int nested(R &h) {
    int s = 0;
    for (const Item &x : h.bag.items) s += x.v;
    for (const Item &x : h.pb->items) s += x.v * 100;
    for (int &e : h.bag.raw) s += e;
    return s;
}
template <class R> int ptr(R *r) {
    int s = 0;
    for (const auto &x : r->names) s += x[0];
    for (int e : (*r).raw) s -= e;
    return s;
}
int main() {
    Bag b;
    b.items.push_back(Item(1)); b.items.push_back(Item(2)); b.items.push_back(Item(3));
    b.names.push_back("ab"); b.names.push_back("cde");
    for (int i = 0; i < 4; i++) b.raw[i] = i + 1;
    copies = 0;
    int a = 6;
    std::printf("%d c%d\n", a, copies);
    int c = byRef(b);
    std::printf("%d c%d\n", c, copies);
    Holder h; h.bag = b; h.pb = &b;
    copies = 0;
    std::printf("%d c%d %d\n", nested(h), copies, ptr(&b));
    return 0;
}
