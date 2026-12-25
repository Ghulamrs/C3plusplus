// [class.free], [class.access]: a class's own operator new and delete, private, used by its members and a friend; a protected one
// through a class derived from it; an array's beside a public scalar's.
#include <cstddef>
#include <cstdio>
#include <cstdlib>

static int held = 0;

class Pool {
    void *operator new(size_t n) { held++; return malloc(n); }
    void *operator new[](size_t n) { held += 10; return malloc(n); }
    void operator delete(void *p) { held--; free(p); }
    void operator delete[](void *p) { held -= 10; free(p); }
public:
    int v;
    static Pool *one(int v) { Pool *p = new Pool; p->v = v; return p; }
    static Pool *many(int n) { return new Pool[n]; }
    static void drop(Pool *p) { delete p; }
    friend void dropAll(Pool *p);
};
void dropAll(Pool *p) { delete[] p; }

struct Base {
    int v;
protected:
    void *operator new[](size_t n) { held += 100; return malloc(n); }
    void operator delete[](void *p) { held -= 100; free(p); }
};
struct Made : Base {
    static Made *make(int n) { return new Made[n]; }
    static void drop(Made *m) { delete[] m; }
};
template <class T> struct Owner { static void drop(T *p) { T::drop(p); } };

class Half {
    void operator delete[](void *p) { free(p); }
public:
    int v;
};

int main() {
    Pool *p = Pool::one(4), *many = Pool::many(3);
    printf("%d %d\n", p->v, held);
    Pool::drop(p);
    dropAll(many);
    Made *m = Made::make(2);
    printf("%d\n", held);
    Owner<Made>::drop(m);
    Half *h = new Half;
    h->v = 6;
    printf("%d %d\n", held, h->v);
    delete h;
    return 0;
}
