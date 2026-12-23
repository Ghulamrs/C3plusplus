// A block's own enumerator is found before anything the class declares, [basic.lookup.unqual]/8 - a data member, a static one,
// an enumerator of the class, of a base or of the class around it - and an outer block's variable is hidden by it alike.
extern "C" int printf(const char *, ...);

namespace n {
enum { far = 90 };
struct InNamespace {
    int f() const { enum { far = 91 }; return far; }
    int g() const { return far; }
};
}

struct Base { enum { inherited = 10 }; };

struct S : Base {
    enum { k = 1 };
    static const int fixed = 2;
    int data;
    S();
    static int call() { return 4; }

    int plain() const { enum { k = 7 }; return k; }
    int block() const {
        int r = k * 100;
        { enum { k = 8 }; r += k * 10; }
        return r + k;
    }
    int variable() const {
        int k = 5, r = 0;
        { enum { k = 6 }; r = k * 10; { int k = 9; r = r * 10 + k; } }
        return r * 10 + k;
    }
    int base() const { enum { inherited = 11 }; return inherited; }
    int statics() const { enum { fixed = 12, call = 13 }; return fixed * 100 + call; }
    int member() const { enum { data = 14 }; return data; }
    int bound() const { enum { k = 3 }; int a[k]; return static_cast<int>(sizeof(a) / sizeof(a[0])); }
    int cased(int v) const { enum { k = 20 }; switch (v) { case k: return 1; default: return 0; } }
    int named() const { enum E { k = 21, next = k + 1 }; E e = next; return e * 100 + k; }

    int own() const { return [] { enum { k = 30 }; return static_cast<int>(k); }(); }
    int around() const { enum { k = 31 }; return [=] { return static_cast<int>(k); }(); }
    int twice() const { enum { data = 32 }; return [=] { return [=] { return static_cast<int>(data); }(); }(); }
    int captured() const {
        enum { k = 33 };
        int r = 0;
        { int k = 34; r = [=] { return k; }(); }
        return r * 100 + [] { return static_cast<int>(k); }();
    }
    int constant() const {
        const int k = 35;
        int r = [] { return k; }();
        { enum { k = 36 }; r = r * 100 + [] { return static_cast<int>(k); }(); }
        return r;
    }
    int noLocal() const { return [] { return static_cast<int>(k); }(); }

    int inLocalClass() const {
        enum { k = 40, other = 41 };
        struct L {
            enum { k = 42 };
            char room[k];
            int mine() const { return k; }
            int theirs() const { return other; }
        };
        L l;
        return (l.mine() * 100 + l.theirs()) * 100 + static_cast<int>(sizeof(l.room));
    }

    struct Nested {
        enum { deep = 50 };
        int f() const { enum { k = 51, deep = 52 }; return k * 100 + deep; }
        int g() const { return k * 100 + deep; }
    };
    int outside() const;
};

S::S() : data(3) {}
int S::outside() const { enum { k = 60 }; return k; }

template <class T> struct Box {
    enum { k = 1, size = sizeof(T) };
    int f() const { enum { k = 70 }; return k; }
    int g() const { enum { size = 71 }; return size; }
    int h() const { return k * 100 + size; }
};

template <class T> int apart(T v) { enum { k = 80 }; return v + k; }

// The two of one name, both made from the parameter.
template <int N> struct Made {
    enum { k = N };
    int f() const { enum { k = N + 1 }; return k; }
    int g() const { return k; }
};

int freeFunction(int k) {
    enum { c = 3 };
    struct In { enum { c = 4 }; char room[c]; int f() const { return c; } };
    struct Out { char room[c]; };
    In in;
    int r = static_cast<int>(sizeof(In) * 10 + sizeof(Out)) * 10 + in.f();
    { enum { k = 6 }; r = r * 10 + k; }
    return r * 10 + k;
}

int main() {
    n::InNamespace in;
    printf("%d %d\n", in.f(), in.g());
    S s;
    printf("%d %d %d\n", s.plain(), s.block(), s.variable());
    printf("%d %d %d\n", s.base(), s.statics(), s.member());
    printf("%d %d %d %d\n", s.bound(), s.cased(20), s.cased(1), s.named());
    printf("%d %d %d\n", s.own(), s.around(), s.twice());
    printf("%d %d %d\n", s.captured(), s.constant(), s.noLocal());
    printf("%d\n", s.inLocalClass());
    S::Nested d;
    printf("%d %d %d\n", d.f(), d.g(), s.outside());
    Box<int> b;
    printf("%d %d %d %d\n", b.f(), b.g(), b.h(), apart(3));
    Made<4> m;
    printf("%d %d %d\n", m.f(), m.g(), freeFunction(5));
    return 0;
}
