// cx-m87an: `last = e.second` chooses K's private operator= ([class.access]/4): refused where the assignment stands,
// in a template's body as outside one - not left for the linker to find the missing definition.
struct K {
    int n;
    K() : n(0) { }
private:
    K &operator=(const K &);
};
struct E { int first; K second; };

template <class T> int keep(const T &e) { K last; last = e.second; return last.n; }

int main() {
    E e;
    return keep(e);
}
