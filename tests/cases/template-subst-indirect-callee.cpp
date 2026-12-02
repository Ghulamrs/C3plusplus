// R5-c step 19: a class template's destructor calls through a data member of non-dependent pointer-to-function type,
// laid after a member whose size is the binding's - the made body reaches it at the program's offset.
#include "lifetime.h"

enum Op { opDestroy, opNone };

struct Tracked {
    int v;
    Tracked(int x);
    ~Tracked();
};
Tracked::Tracked(int x) : v(x) { lfBuilt(this, "Tracked"); }
Tracked::~Tracked() { lfGone(this, "Tracked"); }

static int seen = 0;
static void *manage(Op op, void *p) {
    if (op == opDestroy) {
        seen += static_cast<Tracked *>(p)->v;
        delete static_cast<Tracked *>(p);
    }
    return 0;
}

template <class T> struct Holder {
    T tag_[3];
    void *(*manage_)(Op, void *);
    void *target_;
    Holder(void *(*m)(Op, void *), void *t, T g);
    ~Holder() { if (manage_) manage_(opDestroy, target_); }
};
template <class T> Holder<T>::Holder(void *(*m)(Op, void *), void *t, T g) : manage_(m), target_(t) {
    tag_[0] = g;
}

int main() {
    lfWatch();
    {
        Holder<char> a(manage, new Tracked(3), 'a');
        Holder<long long> b(manage, new Tracked(40), 7);
        Holder<char> c(0, 0, 'c');
        printf("tags %c %d %c\n", a.tag_[0], static_cast<int>(b.tag_[0]), c.tag_[0]);
    }
    printf("seen %d\n", seen);
    return 0;
}
