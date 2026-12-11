// R5: a member template with a default, of a class whose binding holds a pack (function<R(Args...)>'s): its class bound
// by the pack's members, the trial substituted with no re-read and its signature declared as formed.
#include <type_traits>
extern "C" int printf(const char *, ...);

template <class F> struct Call;
template <class R, class... Args> struct Call<R(Args...)> {
    R (*fn)(Args...);
    template <class G, class = typename std::enable_if<!std::is_integral<G>::value>::type> Call(G g) : fn(g) {}
    template <class G, class = typename std::enable_if<std::is_integral<G>::value>::type> R with(G k) { return k; }
};

int add(int a, int b) { return a + b; }
long neg(long a) { return -a; }

int main() {
    Call<int(int, int)> c(add);
    Call<long(long)> d(neg);
    printf("%d %d %ld\n", c.fn(2, 3), c.with(10), d.fn(7));
    return 0;
}
