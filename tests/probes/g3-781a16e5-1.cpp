#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>
int assigns = 0, cps = 0, moves = 0;
struct Cnt { int v; Cnt(int x = 0) : v(x) {} Cnt(const Cnt &o) : v(o.v) { cps++; } Cnt &operator=(const Cnt &o) { v = o.v + 1; assigns++; return *this; } Cnt &operator=(Cnt &&o) { v = o.v + 1000; moves++; return *this; } };
struct Triv { int a; double b; }; struct Conv { long v; Conv &operator=(int x) { v = x * 3; return *this; } Conv &operator=(const std::string &s) { v = (long)s.size(); return *this; } };
struct Elem { int first; std::string symbol; std::vector<int> list; Cnt cnt; Triv triv; std::shared_ptr<int> ptr; std::map<int, std::string> table; std::pair<std::string, Cnt> pr; Conv conv; };
struct Rec { std::vector<Elem> elems; int tail; };
struct Out { std::vector<Elem> elems; std::string joined; Cnt last; int tail; };
struct User {
    template <class R> void copy(const R &r, Out &o) const {
        o.elems.clear();
        for (std::size_t i = 0; i < r.elems.size(); i++) {
            Elem e;
            e.first = r.elems[i].first; e.symbol = r.elems[i].symbol; e.list = r.elems[i].list; e.cnt = r.elems[i].cnt; e.triv = r.elems[i].triv; e.ptr = r.elems[i].ptr; e.table = r.elems[i].table; e.pr = r.elems[i].pr;
            e.conv = r.elems[i].first; e.conv = r.elems[i].symbol;
            e.symbol += r.elems[i].symbol; e.pr.first = r.elems[i].pr.first + r.elems[i].symbol; e.pr.second = r.elems[i].cnt;
            o.joined = o.joined + r.elems[i].symbol; o.last = r.elems[r.elems.size() - 1 - i].cnt;
            o.elems.push_back(e);
        }
        o.elems[0].symbol = r.elems[1].symbol; o.elems[1].list = r.elems[0].list; o.elems[0].cnt = o.elems[1].cnt = r.elems[0].cnt;
        o.tail = r.tail;
    }
};
int main() {
    User u; Rec r; Elem a, b;
    a.first = 3; a.symbol = "x"; a.list.push_back(1); a.cnt.v = 10; a.triv.a = 1; a.triv.b = 1.5; a.ptr = std::make_shared<int>(41); a.table[1] = "one"; a.pr.first = "pa"; a.pr.second.v = 100; a.conv.v = 0;
    b.first = 5; b.symbol = "yz"; b.list.assign(3, 2); b.cnt.v = 20; b.triv.a = 2; b.triv.b = 2.5; b.table[2] = "two"; b.pr.first = "pb"; b.pr.second.v = 200; b.conv.v = 0;
    r.elems.push_back(a); r.elems.push_back(b); r.tail = 9;
    int c0 = cps, a0 = assigns; Out o; u.copy(r, o);
    std::printf("%d %s %s %d %d %d %d %g %d %ld %s %s %d %ld %s %s %d %d %d\n", o.elems[1].first, o.elems[0].symbol.c_str(), o.elems[1].symbol.c_str(), (int)o.elems[0].list.size(), (int)o.elems[1].list.size(), o.elems[0].cnt.v, o.elems[1].cnt.v, o.elems[1].triv.b,
        *o.elems[0].ptr, a.ptr.use_count(), o.elems[0].table[1].c_str(), o.elems[1].pr.first.c_str(), o.elems[1].pr.second.v, o.elems[1].conv.v, o.joined.c_str(), o.elems[0].pr.first.c_str(), o.last.v, o.tail, assigns - a0);
    return 0;
}
