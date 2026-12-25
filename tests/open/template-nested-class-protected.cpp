template <class T> class List {
protected:
    class iterator { public: T *p; iterator() : p(0) {} };
public:
    iterator begin() { return iterator(); }
};
int main() { List<int> l; l.begin(); List<int>::iterator i; return i.p != 0; }
