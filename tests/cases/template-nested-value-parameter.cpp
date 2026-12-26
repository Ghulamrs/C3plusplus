// A class nested in a class template names the value parameter in its own member functions: a constructor's initialiser, a bound, a
// loop and a `case`, inside the class and two classes deep.
extern "C" int printf(const char *, ...);

template <class T, int N> struct Ring {
    T items[N];
    struct Step {
        int at;
        Step(int k) : at(k % N) {}
        Step next() const { return Step(at + 1); }
        int left() const { int n = 0; for (int i = at; i < N; i++) n++; return n; }
    };
    struct Outer {
        struct Inner { int last() const { return N - 1; } };
        Inner in;
        int kind(int k) const { switch (k) { case 0: return 10; case N: return 20; default: return in.last(); } }
    };
    Ring() { for (int i = 0; i < N; i++) items[i] = T(i * i); }
    T after(int k) const { return items[Step(k).next().at]; }
    int room(int k) const { Step s(k); return s.left(); }
    int kind(int k) const { Outer o; return o.kind(k); }
};

int main() {
    Ring<int, 4> r;
    Ring<double, 3> q;
    printf("%d %d %.1f %.1f\n", r.after(3), r.after(6), q.after(1), q.after(5));
    printf("%d %d\n", r.room(5), q.room(3));
    printf("%d %d %d\n", r.kind(4), r.kind(3), r.kind(0));
    printf("%d %d %d\n", q.kind(4), q.kind(3), q.kind(0));
    Ring<int, 4>::Step s(9);
    printf("%d %d\n", s.at, s.next().at);
    return 0;
}
