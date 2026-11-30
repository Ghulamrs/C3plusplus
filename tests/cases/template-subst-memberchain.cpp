// R5-b: a member reached through a bound class's class-typed member - `o.b.m`, `o.p->m`, `o.v[i].m`, a const object's -
// made from the read, the inner member reached and never copied.
extern "C" int printf(const char *, ...);

struct Leaf { int x; double d; };
struct Mid { Leaf l; Leaf arr[3]; Leaf *p; int k; };
struct Top { Mid m; mutable Leaf scratch; };

template <class T> int nested(T &t) { return t.m.l.x + t.m.k; }
template <class T> int arrow(T *t) { return t->m.p->x + t->m.arr[1].x; }
template <class T> double fromConst(const T &t) { return t.m.l.d + t.m.arr[2].d; }
template <class T> void write(T &t, int v) { t.m.l.x = v; t.m.arr[0].x = v + 1; t.m.p->x = v + 2; }
template <class T> void touch(const T &t) { t.scratch.x = 7; }

int main() {
    Leaf outside = { 40, 0.5 };
    Top t;
    t.m.l.x = 1;
    t.m.l.d = 1.25;
    t.m.k = 2;
    for (int i = 0; i < 3; i++) { t.m.arr[i].x = 10 * i; t.m.arr[i].d = 0.5 * i; }
    t.m.p = &outside;
    printf("%d %d %g\n", nested(t), arrow(&t), fromConst(t));
    write(t, 5);
    touch(t);
    printf("%d %d %d %d\n", t.m.l.x, t.m.arr[0].x, outside.x, t.scratch.x);
    return 0;
}
