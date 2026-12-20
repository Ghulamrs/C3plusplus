// `v[i]` over a class no binding changes, in a member of a class template the read makes: the read's operator[] is marked used,
// so its specialization is defined - const and not, of a vector and a map.
#include <cstdio>
#include <map>
#include <vector>

struct Blk {
    int x;
    double w;
};

template <class E> struct Table {
    std::vector<Blk> rows;
    std::map<int, int> hits;
    E at(int i) const { return rows[i].x; }
    E weight(int i) { return rows[i].w * 2; }
    int count(int k) { return hits[k] += 1; }
};

int main() {
    Table<int> t;
    Blk a = { 4, 1.5 }, b = { 9, 2.25 };
    t.rows.push_back(a);
    t.rows.push_back(b);
    Table<double> d;
    d.rows.push_back(b);
    t.count(3);
    std::printf("%d %d %d %.2f %d\n", t.at(0), t.at(1), t.weight(1), d.weight(0), t.count(3));
}
