// Refused though valid, both modes: `virtual ~P() = 0;` - "expected ';'" at the `=`. A destructor may be pure and is
// still defined ([class.dtor]/9). cx-mend9.
extern "C" int printf(const char *, ...);
struct P { virtual ~P() = 0; };
P::~P() { printf("~P\n"); }
struct D : P { int d; D(); };
D::D() : d(4) {}
int main() {
    D d;
    printf("%d\n", d.d);
    return 0;
}
