// [except.ctor]/2 over a member array of a class with a destructor and no constructor: its elements are complete before the
// constructor's body, so a throw from there destroys them, the last first - one element, three, two dimensions and forty.
extern "C" int printf(const char *, ...);

static int order[64];
static int gone = 0;
struct Ends { int v; ~Ends(); };
Ends::~Ends() { order[gone++] = v; }
struct Row { int at, len; };

struct Three {
    Ends e[3];
    Row rows[2];
    Three(int k);
};
Three::Three(int k) { for (int i = 0; i < 3; i++) e[i].v = i + 1; rows[1].at = k; if (k > 0) throw k; }

struct One {
    int n;
    Ends e[1];
    One(int k);
};
One::One(int k) : n(k) { e[0].v = 10 + n; if (k > 0) throw k; }

struct Many {
    Ends grid[2][2];
    Ends e[40];
    Many(int k);
};
Many::Many(int k) {
    for (int i = 0; i < 4; i++) grid[i / 2][i % 2].v = 100 + i;
    for (int i = 0; i < 40; i++) e[i].v = i;
    if (k > 0) throw k;
}

struct Tail {                                 // the member after the array throws, not the body
    Tail(int k);
};
Tail::Tail(int k) { if (k > 0) throw k; }
struct Pack {
    Ends e[2];
    Tail t;
    Pack(int k);
};
Pack::Pack(int k) : e(), t(k) {}

template <class T, int N> struct Shelf {       // the same from a class template
    T held[N];
    int n;
    explicit Shelf(int k) : n(k) {
        for (int i = 0; i < N; i++) held[i].v = 50 + i;
        if (k > 0) throw k;
    }
};

template <class T> static void run(const char *name, int k) {
    gone = 0;
    try { T made(k); printf("%s made\n", name); } catch (int c) { printf("%s caught %d\n", name, c); }
    printf("%s ended %d: %d %d .. %d\n", name, gone, order[0], order[1], order[gone - 1]);
}

int main() {
    run<Three>("three", 0);
    run<Three>("three", 2);
    order[1] = 0;
    run<One>("one", 0);
    run<One>("one", 3);
    run<Many>("many", 0);
    run<Many>("many", 4);
    run<Pack>("pack", 0);
    run<Pack>("pack", 5);
    run<Shelf<Ends, 3> >("shelf", 0);
    run<Shelf<Ends, 3> >("shelf", 6);
    run<Shelf<Ends, 20> >("long shelf", 7);
    return 0;
}
