// cx-m87cb: a parameter `T a` with T an array written in the list is a pointer ([dcl.fct]/5). Wrong under -templates=subst
// at -O0 only (garbage printed; arm64-darwin refuses it): open.sh, which runs without the switch, says it agrees - it stays here.
extern "C" int printf(const char *, ...);
template <class T> int first(T a) { return a[0]; }
int main() {
    int a[3] = { 7, 8, 9 };
    printf("%d %d\n", first<int[3]>(a), first<const int[3]>(a));
    return 0;
}
