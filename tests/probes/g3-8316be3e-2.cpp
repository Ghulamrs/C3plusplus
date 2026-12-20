#include <cstdio>
#include <string>
#include <vector>
int idx = 0;
struct Pt { int x, y; }; struct Elem { Pt at; int first; std::string name; Pt *link; std::vector<Pt> pts; };
template <class T> struct Arr { T d[3]; T &operator[](int i) { idx++; return d[i]; } const T &operator[](int i) const { idx += 10; return d[i]; } const T &at(int i) const { return d[i]; } T *ptr(int i) { return d + i; } };
struct Rec { std::vector<Elem> elems; Arr<Elem> arr; Arr<Arr<Pt> > grid; std::vector<Elem *> ptrs; };
struct Out { int a, b, c, d, e, f, g; std::string s; };
struct User {
    template <class R> void read(const R &r, Out &o) const {
        o.a = r.elems[1].at.x + r.elems[0].at.y * 10; o.b = r.arr[2].first + r.arr[1].at.y * 100; o.c = r.grid[1][2].x + r.grid[0][0].y * 10;
        o.d = r.ptrs[1]->first + r.ptrs[0]->at.x * 10; o.e = r.elems[0].link->y + r.elems[1].pts[0].x * 10 + r.elems[1].pts.back().y * 100;
        o.f = (int)r.elems[1].name.size() + (int)r.arr.at(0).name.size() * 10; o.s = r.elems[0].name + r.arr[1].name;
        o.g = (&r.elems[1])->first + (*r.ptrs[0]).first * 10 + r.elems[r.elems[0].first - 3].first * 100;
    }
    template <class R> void write(R &r, int k) const {
        r.elems[0].first = k; r.elems[1].at.x = k + 1; r.arr[0].at.y = k + 2; r.grid[2][1].x = k + 3; r.ptrs[1]->at.y = k + 4; r.elems[0].link->x = k + 5; r.elems[1].pts[0].y = k + 6;
        r.elems[0].first += r.elems[1].at.x; r.arr[1].first++; --r.arr.ptr(2)->first; r.elems[1].name += r.elems[0].name; r.elems[0].at = r.elems[1].at; r.grid[0][0] = r.grid[2][1];
    }
};
int main() {
    Rec r; Pt p = { 7, 8 }; Elem a, b;
    a.at.x = 1; a.at.y = 2; a.first = 3; a.name = "aa"; a.link = &p; b.at.x = 4; b.at.y = 5; b.first = 6; b.name = "bbb"; b.link = &p; b.pts.push_back(p); b.pts.push_back(a.at);
    r.elems.push_back(a); r.elems.push_back(b); r.arr.d[0] = a; r.arr.d[1] = b; r.arr.d[2] = a; r.ptrs.push_back(&r.elems[0]); r.ptrs.push_back(&r.elems[1]);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { r.grid.d[i].d[j].x = i * 3 + j; r.grid.d[i].d[j].y = i + j; }
    User u; Out o; u.read(r, o); int i1 = idx; u.write(r, 100); Out o2; u.read(r, o2);
    std::printf("%d %d %d %d %d %d %d %s %d | %d %d %d %d %d %d %d %s %d\n", o.a, o.b, o.c, o.d, o.e, o.f, o.g, o.s.c_str(), i1, o2.a, o2.b, o2.c, o2.d, o2.e, o2.f, o2.g, o2.s.c_str(), idx);
    return 0;
}
