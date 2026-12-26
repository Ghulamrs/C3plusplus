// [class.mem]/2: a class nested in a class template has a data member of its own type, incomplete there. The compiler ends on a signal.
template <class T> struct List {
    struct Node { T value; Node next; } head;
    int size() { return 0; }
};
int main() { List<int> l; return l.size(); }
