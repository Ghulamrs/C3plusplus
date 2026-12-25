// ill-formed twin of template-subst-friend-declared: a function the class did not befriend, beside the one it did.
template <class T> class Q { int n; friend int first(const Q<int> &); public: Q() : n(1) {} };
int first(const Q<int> &q) { return q.n; }
int second(const Q<int> &q) { return q.n; }
int main() { Q<int> q; return first(q) + second(q); }
