// A class template with a base that has a destructor, and an in-class constructor with an empty mem-initialiser list
// whose body passes a string literal to printf: refused at the definition ("argument 1 of 'printf' is 'const char [12]'
// and this is 'const char *'", [temp.res]/8) - stricter than the standard; g++ and clang run it (m8r5m10, 2026-12-02).
#include <stdio.h>

struct Dtor {
    int w;
    Dtor();
    ~Dtor();
};
Dtor::Dtor() : w(8) { printf("Dtor()\n"); }
Dtor::~Dtor() { printf("~Dtor %d\n", w); }

struct Plain {
    int z;
    Plain();
};
Plain::Plain() : z(3) { printf("Plain()\n"); }

template <class T> struct Empty : Dtor {
    Plain p;
    T t;
    Empty() { t = w + p.z; printf("Empty() %d\n", t); }
};

int main() {
    Empty<int> e;
    printf("%d %d\n", e.t, e.w);
    return 0;
}
