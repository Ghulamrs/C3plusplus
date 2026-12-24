// [dcl.dcl]/4: a static_assert over a local enumerator of sizeof(T) is read, and asserted under each binding by the replay.
extern "C" int printf(const char *, ...);
template <class T> int asserted(T) { enum { E = sizeof(T), F = E * 2 }; static_assert(E > 0 && F >= 2, "sized"); return E + F; }
int main() {
    printf("%d %d\n", asserted('a'), asserted(1.5));
    return 0;
}
