#include <cstdio>
#include <vector>
int ctors = 0, copies = 0, dtors = 0, byRef = 0, byRval = 0, byVal = 0;
struct Key {
    int v;
    Key(int x = 0) : v(x) { ++ctors; }
    Key(const Key &o) : v(o.v) { ++copies; }
    ~Key() { ++dtors; }
};
struct RefTable { int cells[8]; int score(int a, int b) const { return cells[a] + cells[b] * 10; } int &operator[](const Key &k) { ++byRef; return cells[k.v & 7]; } int &operator[](Key &&k) { ++byRval; return cells[k.v & 7]; } };
struct ValTable { int cells[8]; int score(int a, int b) const { return cells[a] + cells[b] * 10; } int &operator[](Key k) { ++byVal; return cells[k.v & 7]; } };
struct MutTable { int cells[8]; int score(int a, int b) const { return cells[a] + cells[b] * 10; } int &operator[](Key &k) { ++byRef; k.v++; return cells[k.v & 7]; } };
struct Entry { Key label; mutable Key mlabel; };
template <class E> struct Flow {
    int total = 0;
    template <class Fn> void refs(const std::vector<E> &s, Fn f) {
        RefTable at = RefTable();
        for (int k = 0; k < static_cast<int>(s.size()); ++k) { const E &e = s[k]; at[e.label] = k + 1; }
        total += at.score(1, 2) + f(1);
    }
    template <class Fn> void vals(const std::vector<E> &s, Fn f) {
        ValTable at = ValTable();
        for (int k = 0; k < static_cast<int>(s.size()); ++k) { const E &e = s[k]; at[e.label] = k + 1; }
        total += at.score(1, 2) + f(1);
    }
    template <class Fn> void muts(std::vector<E> &s, Fn f) {
        MutTable at = MutTable();
        for (int k = 0; k < static_cast<int>(s.size()); ++k) { E &e = s[k]; at[e.label] = k + 1; }
        total += at.score(2, 3) + f(1);
    }
    template <class Fn> void mutable_(const std::vector<E> &s, Fn f) {
        MutTable at = MutTable();
        for (int k = 0; k < static_cast<int>(s.size()); ++k) { const E &e = s[k]; at[e.mlabel] = k + 1; }
        total += at.score(5, 6) + f(1);
    }
};
struct One { int operator()(int x) const { return x; } };
int main() {
    std::vector<Entry> v(3);
    v[0].label.v = 1; v[1].label.v = 2; v[2].label.v = 1;
    v[0].mlabel.v = 4; v[1].mlabel.v = 5; v[2].mlabel.v = 4;
    ctors = copies = dtors = 0;
    Flow<Entry> fl;
    fl.refs(v, One()); std::printf("%d copies=%d dtors=%d ref=%d rval=%d val=%d\n", fl.total, copies, dtors, byRef, byRval, byVal);
    fl.vals(v, One()); std::printf("%d copies=%d dtors=%d ref=%d rval=%d val=%d\n", fl.total, copies, dtors, byRef, byRval, byVal);
    fl.muts(v, One()); std::printf("%d copies=%d dtors=%d ref=%d rval=%d val=%d\n", fl.total, copies, dtors, byRef, byRval, byVal);
    fl.mutable_(v, One()); std::printf("%d copies=%d dtors=%d ref=%d rval=%d val=%d %d %d\n", fl.total, copies, dtors, byRef, byRval, byVal, v[0].label.v, v[0].mlabel.v);
    return 0;
}
