// cx-m87an: an enumerator with no value is one more than the one before it, and must fit the enum-base as a written
// value must ([dcl.enum]/5) - here at the edge of each base it fits, in a template's block under a binding as outside one.
extern "C" int printf(const char *, ...);

enum U : unsigned char { X = 254, Y };
enum class C : signed char { Lo = -128, Next, Hi = 126, Top };
enum Plain { P = 2147483646, Q };

template <class V> int edge(V) { enum S : signed char { L = sizeof(V) * 126, M }; return M; }
template <class V> int wide(V) { enum S : short { L = sizeof(V) * 127, M }; return M; }

int main() {
    printf("%d %d %d\n", Y, static_cast<int>(C::Next), static_cast<int>(C::Top));
    printf("%d %d %d\n", Q, edge('a'), wide('a'));
    return 0;
}
