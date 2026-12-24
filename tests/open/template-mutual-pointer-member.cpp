// [temp.inst]/1: naming `List<T> *` makes no List<int>. Both modes make it there, inside the unfinished Node<int> that List holds
// by value, and refuse the program: "'end' has an incomplete type" (cx-mend11, 2026-12-24; List<int> named first compiles).
extern "C" int printf(const char *, ...);
template <class T> struct List;
template <class T> struct Node { List<T> *owner; T v; int first() const { return owner->end.v; } };
template <class T> struct List { Node<T> end; int n; };
int main() {
    Node<int> k; List<int> l;
    l.end.v = 5; l.n = 1; l.end.owner = 0; k.owner = &l; k.v = 2;
    printf("%d %d\n", k.first(), k.owner->n);
    return 0;
}
