// Refused though valid, in both modes ("expected a template argument, and this is not an integer constant expression"): a const
// local initialised by braces from sizeof(T), and a static const one initialised by `=`, as a template argument. cx-mend10.
extern "C" int printf(const char *, ...);
template <int N> struct Tag { enum { v = N * 2 }; };
template <class T> int braced(T) { const int k{sizeof(T)}; return Tag<k>::v; }
template <class T> int fixed(T) { static const int k = sizeof(T); return Tag<k>::v; }
int main() { printf("%d %d %d %d\n", braced('a'), braced(1.5), fixed('a'), fixed(1.5)); return 0; }
