// A pair of function templates called with two bindings, the second no more ambiguous than the first.
extern "C" int printf(const char *, ...);
template <class T> decltype(T() % 2) rest(T, int) { return 1; }
template <class T> int rest(T, long) { return 2; }
template <class T> decltype(T() % 2) one(T) { return 3; }
int one(...) { return 4; }
template <class T> int pick(T, T *) { return 5; }
template <class T> int pick(T, long) { return 6; }
template <class T> int twice(T t) { return rest(t, 0); }
namespace n { struct S { }; template <class T> int far(T, int) { return 7; } }
template <class T> int far(T *, int) { return 8; }
int main() {
    int i = 1; double d = 2; n::S s;
    printf("%d %d %d\n", rest(i, 0), rest(d, 0), rest(i, 0));
    printf("%d %d\n", one(i), one(d));
    printf("%d %d\n", pick(i, &i), pick(d, 0L));
    printf("%d %d\n", twice(i), twice(d));
    printf("%d %d\n", far(&i, 1), n::far(s, 1));
    return 0;
}
