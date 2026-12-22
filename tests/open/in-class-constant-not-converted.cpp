// [conv.integral], [conv.bool]: a static const member's in-class constant is the converted value; a constant expression reads
// the initialiser's own here, 300 and 9 (cx-m87g, 2026-12-23: Parser::declareStaticMember records it before the conversion).
extern "C" int printf(const char *, ...);
struct S { static const unsigned char c = 300 - 0; static const bool b = 8; };
int c = S::c, b = S::b + 1;
int main() { printf("%d %d\n", c, b); return 0; }
