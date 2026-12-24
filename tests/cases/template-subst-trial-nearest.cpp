// A return decltype judged from the read (memberTyped, freeTyped): a member two bases up, an element of a const array member, a
// converted argument; and dropped where a part has none: no such member, a class nothing converts, `T()` with no default constructor.
extern "C" int printf(const char *, ...);
struct Root { int g() const { return 2; } };
struct Mid : Root {};
struct Leaf : Mid { int arr[2]; };
struct Other { int k; };
struct Needs { int n; Needs(int v, int w = 1) : n(v + w) {} int g() const { return n; } };
struct Link { Link *next; int n; };
struct Short { int next; };
bool no(bool b) { return !b; }
int both(int a, char b) { return a + b; }

template <class T> auto call(const T &t, int) -> decltype(t.g()) { return t.g(); }
template <class T> long call(const T &, long) { return -1; }
template <class T> auto made(const T &t, int) -> decltype(T().g()) { return t.g(); }
template <class T> long made(const T &, long) { return -2; }
template <class T> auto item(T &t, int) -> decltype(t.arr[1]) { return t.arr[1]; }
template <class T> long item(T &, long) { return -3; }
template <class T> auto via(T t, int) -> decltype(t.next->n) { return t.next->n; }
template <class T> long via(T, long) { return -4; }
template <class T> auto flip(T t) -> decltype(no(t)) { return no(t); }
template <class T> auto pair(T t) -> decltype(both(t, t)) { return both(t, t); }

int main() {
    Leaf leaf; Other other = { 1 }; Needs needs(4);
    leaf.arr[0] = 5; leaf.arr[1] = 6;
    const Leaf fixed = leaf;
    Link link = { 0, 8 }; Short brief = { 1 };
    link.next = &link;
    printf("%d %d\n", static_cast<int>(call(leaf, 0)), static_cast<int>(call(other, 0)));
    printf("%d %d\n", static_cast<int>(made(leaf, 0)), static_cast<int>(made(needs, 0)));
    item(leaf, 0) = 7;
    const int &r = item(fixed, 0);
    printf("%d %d %d %d\n", leaf.arr[1], r, &r == &fixed.arr[1], static_cast<int>(item(other, 0)));
    printf("%d %d %d\n", static_cast<int>(via(link, 0)), static_cast<int>(via(brief, 0)), static_cast<int>(via(3, 0)));
    printf("%d %d\n", static_cast<int>(flip(3)), pair(static_cast<short>(4)));
    return 0;
}
