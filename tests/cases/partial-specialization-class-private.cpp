// [class.access]/2: the members of a class written `class` are private by default, a partial specialization's too.
template <class T> class G { public: int w; };
template <class T> class G<T *> { int v; };
int main() { G<int *> g; g.v = 1; return 0; }
