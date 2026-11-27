// [class.nest]/3: a nested class declared in its class may be defined outside it, `struct Outer::Inner {...};`.
// Once refused with "expected a name" at the '::' (tests/open from M2.1, 2026-10-24); agrees with clang's 42 since,
// moved here by lane m8r4e (R4's close of the register, 2026-11-27).
extern "C" int printf(const char *, ...);
struct Outer { struct Inner; int k; };
struct Outer::Inner { int v; int twice() const { return 2 * v; } };
int main() {
    Outer::Inner i = { 21 };
    printf("%d\n", i.twice());
    return 0;
}
