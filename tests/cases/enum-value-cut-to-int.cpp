// Microsoft's ABI: an enumeration with no enum-base is int whatever its enumerators, each value cut to it - Itanium's rule is
// enum-value-past-int's.
extern "C" int printf(const char *, ...);
const char *k(int) { return "int"; }
const char *k(unsigned) { return "unsigned"; }
const char *k(long long) { return "llong"; }
enum Flag { None = 0, High = 0x80000000u };
enum Far { Near = 1, Off = 5000000000LL };
enum Next { N0 = 2147483647, N1 };
int main() {
    Flag f = High;
    Next n = N1;
    printf("%d %d %d\n", (int)sizeof(Flag), (int)sizeof(Far), (int)sizeof(Next));
    printf("%s %s %s\n", k(High), k(Off), k(N1));
    printf("%d %d %d %d %d\n", f > 0, High > 0, n > 0, N1 > 0, (int)Off);
    return 0;
}
