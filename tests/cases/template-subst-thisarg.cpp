// cx-m86i: a dependent-name call over `this` and a string literal in a class template's members - the ledger's
// lfBuilt(this, "C") - made from the read where ADL over the class's namespaces adds no function to the definition's set.
#include <stdio.h>

static int seen = 0;
static void note(const void *p, const char *what) { seen++; printf("%s %d\n", what, p != 0); }
static int tally(const void *p, int k) { return p != 0 ? k : -k; }

template <class T> struct Cell {
    T v;
    Cell(T x);
    ~Cell() { note(this, "gone"); }
    int weight() const { return tally(this, v * 2); }
    void touch() { note(this, "touch"); }
};
template <class T> Cell<T>::Cell(T x) : v(x) { note(this, "built"); }

int main() {
    {
        Cell<int> a(4);
        Cell<char> b('c');
        a.touch();
        printf("%d %d\n", a.weight(), b.weight());
    }
    printf("seen %d\n", seen);
    return 0;
}
