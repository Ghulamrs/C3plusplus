// A local enumerator over a dependent sizeof, alignof or local constant, wherever its value is read, under bindings of different size.
extern "C" int printf(const char *, ...);
struct Tw { char c[2]; };
template <class T> int a() { enum { E = sizeof(T), F = E + 1, G }; return E * 100 + F * 10 + G; }
template <class T> int b() { enum { E = sizeof(T) }; int x[E + 1] = { 3 }; return static_cast<int>(sizeof x / sizeof x[0]) + x[0]; }
template <class T> int c() { enum { E = sizeof(T) }; return static_cast<int>(sizeof(char[E + 2])); }
template <class T> int d() { enum { E = alignof(T) }; const int k = E; static int s = k; return s + E; }
template <class T> int e() { const int k = sizeof(T); enum { E = k }; return E; }
template <class T> int f() { enum { E = sizeof(T) }; int t = 0; for (int i = 0; i < E; i++) t += E; return t; }
template <class T> int g() { enum { E = sizeof(T) }; return [](int x) { return x + E; }(1); }
template <class T> struct M { int h() { enum { E = sizeof(T) }; static int s = E + 1; return s; } template <class U> int i() { enum { E = sizeof(U) + sizeof(T) }; return E; } };
template <class T> int j(T t) { enum { E = sizeof t }; return E; }
template <class T> int k() { typedef T Q; enum { E = sizeof(Q) }; return E; }
template <class T> int l() { enum K { E = sizeof(T) }; K v = E; return v; }
template <class T> int m() { static const char s[] = "ab"; static T v = T(3); static T *p = &v; return s[1] + static_cast<int>(*p); }
template <class T> int n() { static int z; static int y[2]; return static_cast<int>(sizeof(T)) + z++ + y[1]++; }
int main() {
  printf("%d %d ", a<char>(), a<int>()); printf("%d %d ", b<char>(), b<int>()); printf("%d %d ", c<char>(), c<int>()); printf("%d %d ", d<char>(), d<int>());
  printf("%d %d ", e<char>(), e<int>()); printf("%d %d ", f<char>(), f<int>()); printf("%d %d ", g<char>(), g<int>()); M<char> x; M<int> y;
  printf("%d %d %d %d ", x.h(), y.h(), x.i<Tw>(), y.i<double>()); printf("%d %d ", j<char>(1), j<int>(1)); printf("%d %d ", k<char>(), k<int>()); printf("%d %d ", l<char>(), l<int>());
  printf("%d %d ", m<char>(), m<int>()); const int q = n<int>(), r = n<int>(), s = n<char>(); printf("%d %d %d", q, r, s);
  printf("\n");
  return 0; }
