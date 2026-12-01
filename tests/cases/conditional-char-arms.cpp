// [expr.cond]/6: arms of one arithmetic type give that type - `c ? ch : 'c'` is a char, not an int; arms
// of two types meet at the usual arithmetic conversions - signed and unsigned char, char and short give int.
#include <cstdio>
static const char *which(char) { return "char"; }
static const char *which(signed char) { return "signed char"; }
static const char *which(unsigned char) { return "unsigned char"; }
static const char *which(short) { return "short"; }
static const char *which(int) { return "int"; }
static const char *which(bool) { return "bool"; }
int main(int argc, char **) {
    bool c = argc >= 0;   // sim6747 --run passes argc 0 (tests/tms6747-sim.txt); true everywhere, not folded
    char ch = 'a', dh = 'b';
    const char kh = 'k';
    signed char sc = 1;
    unsigned char uc = 2;
    short sh = 3;
    bool b = false;
    printf("%d %s\n", (int)sizeof(c ? ch : 'c'), which(c ? ch : 'c'));
    printf("%d %s\n", (int)sizeof(c ? 'x' : 'y'), which(c ? 'x' : 'y'));
    printf("%d %s\n", (int)sizeof(c ? ch : dh), which(c ? ch : dh));
    printf("%d %s\n", (int)sizeof(c ? kh : 'z'), which(c ? kh : 'z'));
    printf("%d %s\n", (int)sizeof(c ? sc : (signed char)4), which(c ? sc : (signed char)4));
    printf("%d %s\n", (int)sizeof(c ? uc : (unsigned char)5), which(c ? uc : (unsigned char)5));
    printf("%d %s\n", (int)sizeof(c ? sc : uc), which(c ? sc : uc));
    printf("%d %s\n", (int)sizeof(c ? ch : sh), which(c ? ch : sh));
    printf("%d %s\n", (int)sizeof(c ? sh : (short)6), which(c ? sh : (short)6));
    printf("%d %s\n", (int)sizeof(c ? b : true), which(c ? b : true));
    char got = c ? ch : 'c';
    printf("%c %c %d\n", got, !c ? ch : 'c', (c ? sc : uc) + (c ? ch : 'c'));
    return 0;
}
