// [dcl.enum]/5-7: an enumeration with no enum-base takes the first of int, unsigned, long, unsigned long that holds every
// enumerator, and promotes to it ([conv.prom]/3). Microsoft's ABI keeps int: enum-value-cut-to-int is that target's case.
extern "C" int printf(const char *, ...);
const char *k(int) { return "int"; }
const char *k(unsigned) { return "unsigned"; }
const char *k(long) { return "signed wide"; }
const char *k(unsigned long) { return "unsigned wide"; }
const char *k(long long) { return "signed wide"; }
const char *k(unsigned long long) { return "unsigned wide"; }

enum Small { S0 = -5, S1 = 2147483647 };
enum Flag { None = 0, High = 0x80000000u };
enum Mix { Neg = -1, Big = 0x80000000u };
enum Far { Near = 1, Off = 5000000000LL };
enum Top { T0, T1 = 0xFFFFFFFFFFFFFFFFull };
enum Next { N0 = 2147483647, N1 };
enum Low { L0 = -2147483647 - 1, L1 = -3000000000LL };
enum Within { W0 = 1u << 31, W1 = W0 + 1, W2 = sizeof(W0), W3 = W0 > 0, W4 = 4294967295u, W5, W6 = sizeof(W5) };

const char *flag(Flag) { return "Flag"; }
const char *flag(unsigned) { return "unsigned"; }

struct Held {
    char c;
    Far far;
    Flag bits : 32;
    enum { In = 3000000000u } in;
    enum Mode { Off = 0, On = 0x90000000u } mode;
};

Far table[] = { Near, Off, Near };
const Flag fixed = High;

int name(Far f) {
    switch (f) {
        case Near: return 1;
        case Off: return 2;
    }
    return 0;
}

int main() {
    printf("%s %s %s %s %s %s %s\n", k(S1), k(High), k(Big), k(Off), k(T1), k(N1), k(L1));
    printf("%d %d %d %d %d %d %d\n", (int)sizeof(Small), (int)sizeof(Flag), (int)sizeof(Mix), (int)sizeof(Far), (int)sizeof(Top),
           (int)sizeof(Next), (int)sizeof(Low));
    Flag f = High;
    Mix m = Big;
    Far o = Off;
    Top t = T1;
    Next n = N1;
    Low l = L1;
    printf("%d %d %d %d %d %d\n", f > 0, m > 0, o > 4000000000LL, t > 0, n > 0, l < 0);
    printf("%d %d %d %d\n", High > 0, Big > Neg, Neg < 0, fixed == High);
    printf("%lld %lld %llu %u %lld\n", (long long)o, (long long)m, (unsigned long long)t, (unsigned)n, (long long)l);
    printf("%u %d %d %u %d\n", (unsigned)W1, (int)W2, (int)W3, (unsigned)W4, (int)W6);
    printf("%s %s %s\n", flag(f), k(f + 1), k(f | High));
    printf("%d %d %d\n", (f >> 31) == 1, (int)(f / 2 == 1073741824u), (int)(o % 7));
    printf("%d %d\n", name(Near), name(o));
    Held h;
    h.c = 1; h.far = Off; h.bits = High; h.in = Held::In; h.mode = Held::On;
    printf("%d %d %d %d %d\n", h.far == Off, h.bits == High, h.in > 0, h.mode > Held::Off, (int)sizeof(h.in));
    printf("%d %d %d\n", (int)sizeof table, table[1] == Off, table[2] == Near);
    switch (f) { case None: printf("none\n"); break; case High: printf("high\n"); break; }
    Far *p = table + 1;
    double d = *p;
    bool b = T1;
    printf("%.0f %d %d\n", d, b, (int)(p - table));
    const Far &r = o;
    Far from = static_cast<Far>(4294967296LL);
    printf("%d %d %d\n", r == *p, from > 1, from != Near);
    enum { Local = 0xF0000000u, Second };
    printf("%d %s %d\n", Second > Local, k(Second), (int)sizeof(Local));
    return 0;
}
