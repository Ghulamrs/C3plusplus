#include <cstdio>
struct Rec { int a; };
struct Table {
    int k;
    static int both(int v) { return v + 10; }
    int both(double v) const { return static_cast<int>(v) + k + 100; }
};
struct Sub : Table {
    template <class R> int viaThis(const R &r) const { return Table::both(r.a) + Table::both(2.5); }
};
int main() {
    Rec r = { 3 };
    Sub s; s.k = 50;
    std::printf("%d\n", s.viaThis(r));
    return 0;
}
