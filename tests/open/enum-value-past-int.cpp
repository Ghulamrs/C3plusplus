// Open: an enumeration with no fixed underlying type takes one that holds every enumerator ([dcl.enum]/6); here it is int, so an
// enumerator past INT_MAX is negative, in and out of templates, both modes. cx-m87ay. (Microsoft's ABI keeps int: Itanium's alone.)
extern "C" int printf(const char *, ...);
enum Flag { None = 0, High = 0x80000000u };
enum Far { Near = 1, Off = 5000000000LL };
template <class T> int local(T) { enum K { A = sizeof(T), B = 4000000000u }; K v = B; return v > 0; }
int main() {
    Flag f = High;
    Far o = Off;
    printf("%d %d %d %d\n", f > 0, High > 0, o > 4000000000LL, static_cast<int>(sizeof o));
    printf("%d\n", local(1));
    return 0;
}
