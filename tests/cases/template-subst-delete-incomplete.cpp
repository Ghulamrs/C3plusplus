// R5-i: `delete static_cast<Node<T> *>(p)` in a class template's members, Node a class template declared before the list and
// completed after it (as <__tree>'s __tree_node): the read names Node<T> over the parameters and leaves it incomplete; made where
// the member is, its destructor by symbol, a virtual one through the deleting slot. Own<Rec>: a class made while Rec was incomplete.
#include "lifetime.h"

struct Link { Link *next; };
struct Val { int v; explicit Val(int x); Val(const Val &o); ~Val(); };
Val::Val(int x) : v(x) { lfBuilt(this, "Val"); }
Val::Val(const Val &o) : v(o.v) { lfBuilt(this, "Val"); }
Val::~Val() { lfGone(this, "Val"); }

template <class T> struct Node;
template <class T> struct VNode;

template <class T> struct List {
    Link *head;
    List();
    void push(const T &v) { Node<T> *n = new Node<T>(v); n->next = head; head = n; }
    int sum() const { int s = 0; for (Link *x = head; x != 0; x = x->next) s += static_cast<Node<T> *>(x)->value.v; return s; }
    void destroy(Link *x) { delete static_cast<Node<T> *>(x); }
    void clear() { while (head != 0) { Link *x = head; head = head->next; destroy(x); } }
};
template <class T> List<T>::List() : head(0) {}

template <class T> struct VList {
    Link *head;
    VList();
    void push(const T &v) { VNode<T> *n = new VNode<T>(v); n->next = head; head = n; }
    void destroy(Link *x) { delete static_cast<VNode<T> *>(x); }
    void drop() { Link *x = head; head = head->next; destroy(x); }
};
template <class T> VList<T>::VList() : head(0) {}

template <class T> struct Node : Link { T value; explicit Node(const T &v); ~Node(); };
template <class T> Node<T>::Node(const T &v) : value(v) { lfBuilt(this, "Node"); }
template <class T> Node<T>::~Node() { lfGone(this, "Node"); }

template <class T> struct VNode : Link { T value; explicit VNode(const T &v); virtual ~VNode(); };
template <class T> VNode<T>::VNode(const T &v) : value(v) { lfBuilt(this, "VNode"); }
template <class T> VNode<T>::~VNode() { lfGone(this, "VNode"); }

template <class T> struct Own {
    T *p_;
    explicit Own(T *p) : p_(p) {}
    ~Own() { delete p_; }
};
struct Rec;
struct Holder { Own<Rec> h; explicit Holder(Rec *r); };
struct Rec { int v; explicit Rec(int x); ~Rec(); };
Rec::Rec(int x) : v(x) { lfBuilt(this, "Rec"); }
Rec::~Rec() { lfGone(this, "Rec"); }
Holder::Holder(Rec *r) : h(r) {}

int main() {
    lfWatch();
    List<Val> l;
    const Val a(3), b(4), c(5);
    l.push(a), l.push(b), l.push(c);
    printf("%d\n", l.sum());
    l.clear();
    VList<Val> vl;
    vl.push(a), vl.push(c);
    vl.drop(), vl.drop();
    printf("%d\n", vl.head == 0);
    Holder h(new Rec(7));
    printf("%d\n", h.h.p_->v);
    return 0;
}
