#include <cstdio>
#include <deque>
#include <map>
#include <string>
#include <vector>
struct Inner { int a; double b; }; struct Elem { int first; unsigned count; Inner in; const char *tag; long long wide; char c; bool flag; int arr[2]; Inner *pin; };
struct Rec { std::vector<Elem> elems; std::deque<Elem> dq; std::map<int, Elem> byKey; std::vector<Elem> raw; std::vector<std::vector<Elem> > grid; int tail; };
struct Out { std::vector<Elem> elems; long long sum; double dsum; std::string tags; int tail; };
struct User {
    template <class R> void copy(const R &r, Out &o) const {
        o.elems.clear(); o.sum = 0; o.dsum = 0;
        for (std::size_t i = 0; i < r.elems.size(); i++) {
            Elem e;
            e.first = r.elems[i].first; e.count = r.elems[i].count; e.in.a = r.elems[i].in.a; e.in.b = r.elems[i].in.b; e.tag = r.elems[i].tag; e.wide = r.elems[i].wide; e.c = r.elems[i].c; e.flag = r.elems[i].flag;
            e.arr[0] = r.elems[i].arr[1]; e.arr[1] = r.elems[i].arr[0]; e.pin = r.elems[i].pin; e.in = r.elems[i].in;
            o.elems.push_back(e);
            o.sum += r.elems[i].first + r.elems[i].wide + r.elems.at(i).count + r.elems[r.elems.size() - 1 - i].c + r.dq[i].first * 10 + r.raw[i].first * 100 + r.grid[0][i].first * 1000 + r.elems[i].pin->a;
            o.dsum += r.elems[i].in.b + r.elems.front().in.b + r.elems.back().in.b * 2 + r.dq[i].in.b;
            o.tags += r.elems[i].tag; if (r.elems[i].flag) o.tags += r.elems[i].c;
        }
        o.sum += r.byKey.find(7)->second.first * 100000;
        o.tail = r.tail + r.elems[0].arr[1] + (r.elems[1].first > r.elems[0].first ? r.elems[1].count : r.elems[0].count);
    }
};
int main() {
    User u; Rec r; Inner i1 = { 11, 0.5 }, i2 = { 22, 0.25 };
    Elem a = { 3, 4, { 1, 1.5 }, "ta", 1LL << 40, 'x', true, { 7, 8 }, &i1 }, b = { 5, 6, { 2, 2.5 }, "tb", -5, 'y', false, { 9, 10 }, &i2 };
    r.elems.push_back(a); r.elems.push_back(b); r.dq.push_back(b); r.dq.push_back(a); r.byKey[7] = b; r.raw.push_back(a); r.raw.push_back(b); r.grid.push_back(r.elems); r.tail = 9;
    Out o; u.copy(r, o);
    std::printf("%d %u %d %g %s %lld %c %d %d %d %d | %lld %g %s %d\n", o.elems[0].first, o.elems[0].count, o.elems[1].in.a, o.elems[1].in.b, o.elems[1].tag, o.elems[0].wide, o.elems[1].c, (int)o.elems[0].flag, o.elems[0].arr[0], o.elems[1].arr[1], o.elems[1].pin->a, o.sum, o.dsum, o.tags.c_str(), o.tail);
    return 0;
}
