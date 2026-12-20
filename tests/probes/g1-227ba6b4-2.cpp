#include <cstdio>
struct Rec { int a; };
struct Table {
    int k;
    static int stat(int v) { return v + 1; }
    int inst(int v) const { return v + k; }
    static int both(int v) { return v + 10; }
    int both(double v) const { return static_cast<int>(v) + k + 100; }
    virtual int virt(int v) const { return v + 1000; }
    virtual ~Table() {}
protected:
    static int hidden(int v) { return v * 7; }
    friend struct Friend;
};
struct Sub : Table {
    int virt(int v) const { return v + 2000; }
    template <class R> int viaThis(const R &r) const { return Table::stat(r.a) + Table::inst(r.a) + Table::both(r.a) + Table::virt(r.a) + Table::hidden(r.a); }
    template <class R> static int noThis(const R &r) { return Table::stat(r.a) + Table::both(r.a) + Table::hidden(r.a); }
};
struct Friend { template <class R> static int peek(const R &r) { return Table::hidden(r.a) + Table::stat(r.a); } };
template <class R> int viaObject(const R &r, const Sub &s) { return s.Table::inst(r.a) + s.Table::virt(r.a) + s.stat(r.a) + s.Table::stat(r.a); }
template <class R> int pointers(const R &r) { int (*fp)(int) = Table::stat; int (*fq)(int) = &Table::both; return fp(r.a) + fq(r.a) * 10; }
int main() {
    Rec r = { 3 };
    Sub s; s.k = 50;
    std::printf("%d %d %d %d %d\n", s.viaThis(r), Sub::noThis(r), Friend::peek(r), viaObject(r, s), pointers(r));
    return 0;
}
