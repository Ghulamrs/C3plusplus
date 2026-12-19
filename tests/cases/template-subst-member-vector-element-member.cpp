#include <cstdio>
#include <vector>

struct Elem { int first; unsigned count; };
struct Rec { std::vector<Elem> elems; int tail; };
struct Out { std::vector<Elem> elems; int tail; };

struct User {
    template <class R> void copy(const R &r, Out &o) const;
};

template <class R> void User::copy(const R &r, Out &o) const {
    o.elems.clear();
    for (std::size_t i = 0; i < r.elems.size(); i++) {
        Elem e;
        e.first = r.elems[i].first;
        e.count = r.elems[i].count;
        o.elems.push_back(e);
    }
    o.tail = r.tail;
}

int main() {
    User u;
    Rec r;
    Elem a = { 3, 4 }, b = { 5, 6 };
    r.elems.push_back(a);
    r.elems.push_back(b);
    r.tail = 9;
    Out o;
    u.copy(r, o);
    std::printf("%d %u %d %u %d\n", o.elems[0].first, o.elems[0].count, o.elems[1].first, o.elems[1].count, o.tail);
    return 0;
}
