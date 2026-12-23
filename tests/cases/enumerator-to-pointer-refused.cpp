// [conv.ptr]/1: an enumerator of value 0 is no null pointer constant.
extern "C" int printf(const char *, ...);
template <class T> struct S { enum E { a = 0 }; static int *v; }; template <class T> int *S<T>::v = a; int main() { return S<int>::v != 0; }
