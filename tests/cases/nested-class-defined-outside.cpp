// [class.nest]/3: a nested class declared in its class may be defined outside it, `struct Outer::Inner {...};`.
// Once refused with "expected a name" at the '::' (tests/open from M2.1, 2026-10-24); agreeing with clang's 42 before R4,
// moved here by lane m8r4e when R4 emptied the register's agreeing entries (2026-11-27).
extern "C" int printf(const char *, ...);
struct Outer { struct Inner; int k; };
struct Outer::Inner { int v; int twice() const { return 2 * v; } };
int main() {
    Outer::Inner i = { 21 };
    printf("%d\n", i.twice());
    return 0;
}
