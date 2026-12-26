// [conv.prom]/4 with CWG 1601: an enumeration whose underlying type is fixed as char prefers f(char) to f(int). Answered f(int) here, in and
// out of templates, in both modes.
extern "C" int printf(const char *, ...);
enum Tiny : char { Bit = 1 };
const char *kind(int) { return "int"; }
const char *kind(char) { return "char"; }
int main() {
    printf("%s\n", kind(Bit));
    return 0;
}
