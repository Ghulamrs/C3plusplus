// A class with a virtual base built as a static object: a global, a global array and a static local. Each is a
// complete object, so cl's hidden most-derived flag is 1 at every call ([class.base.init]/7); were it 0, V would go
// unbuilt - no "+V" and no vbtable pointer, so reading `v` through W would read garbage.
extern "C" { int printf(const char *, ...); }
struct V { V(); int v; };
struct W : virtual V { W(); W(int); int w; };
V::V() : v(7) { printf("+V "); }
W::W() : w(1) { printf("+W "); }
W::W(int k) : w(k) { printf("+W%d ", k); }
W g;
W gi(5);
W ga[2];
static int sum(const W &x) { return x.v + x.w; }
static int local() { static W s(4); return sum(s); }
int main(void) {
    printf("| ");
    int l = local();
    printf("|\n%d %d %d %d %d\n", sum(g), sum(gi), sum(ga[0]), sum(ga[1]), l);
    return 0;
}
