// cx-m87aw: a call with no dependent part whose callee is a function template's specialization ([temp.nondep]) that another
// request has made already - by an explicit list, deduced at the definition, a written value - in a function and a member.
extern "C" int printf(const char *, ...);
template <class T> int size() { return static_cast<int>(sizeof(T)); }
template <class T> T twice(T v) { return v + v; }
template <int N> int scaled() { return N * 3; }
int twice(char) { return -1; }
template <class T> int listed(T t) { return size<double>() + static_cast<int>(t); }
template <class T> int deduced(T t) { return twice(4) + twice('a') + static_cast<int>(t); }
template <class T> int valued(T t) { return scaled<7>() + static_cast<int>(t); }
template <class T> struct M {
    int get(T t) const { return twice(5) * 100 + size<char>() + static_cast<int>(t); }
};
int main() {
    printf("%d %d %d %d %d\n", size<double>(), size<char>(), twice(4), twice(5), scaled<7>());
    printf("%d %d\n", listed(1), listed(2.5));
    printf("%d %d\n", deduced(1), deduced(2.5));
    printf("%d %d\n", valued(1), valued(2.5));
    M<int> m;
    M<double> d;
    printf("%d %d\n", m.get(1), d.get(2.5));
    return 0;
}
