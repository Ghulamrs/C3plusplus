// A placement new whose address is a member's call, `new (backSlot()) T(v)`, of a class with a destructor, as deque's push_back.
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <new>
#include <string>
#include <utility>

struct Tag {
    int v;
    static int live;
    Tag(int x) : v(x) { live++; }
    Tag(const Tag &o) : v(o.v + 100) { live++; }
    Tag(Tag &&o) : v(o.v + 1000) { o.v = -1; live++; }
    ~Tag() { live--; }
};
int Tag::live = 0;

template <class T> struct Box {
    T *mem;
    int n;
    Box() : mem(static_cast<T *>(std::malloc(4 * sizeof(T)))), n(0) {}
    ~Box() { while (n > 0) slotAt(--n)->~T(); std::free(mem); }
    T *slotAt(int i) { return mem + i; }
    T *next() { return slotAt(n); }
    void put(const T &v) { new (next()) T(v); n++; }
    void put(T &&v) { new (next()) T(std::move(v)); n++; }
    T &at(int i) { return *slotAt(i); }
};

int main() {
    {
        Box<Tag> b;
        Tag t(5);
        b.put(t);
        b.put(Tag(7));
        std::printf("%d %d %d %d\n", b.at(0).v, b.at(1).v, t.v, Tag::live);
        Box<std::string> s;
        std::string w("ab");
        s.put(w);
        s.put(std::string("cd"));
        std::printf("%s %s %d\n", s.at(0).c_str(), s.at(1).c_str(), s.n);
    }
    std::deque<std::string> d;
    std::string x("ef");
    d.push_back(x);
    d.push_back(std::string("gh"));
    d.push_front(x);
    d.push_front(std::string("ij"));
    std::printf("%d %s %s %s %s %d\n", (int)d.size(), d[0].c_str(), d[1].c_str(), d[2].c_str(), d[3].c_str(), Tag::live);
}
