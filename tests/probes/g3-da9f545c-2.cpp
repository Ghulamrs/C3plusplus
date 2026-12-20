#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
struct Leaf { std::string t; long long i; Leaf() : i(0) {} };
typedef std::map<int, Leaf> Obj;
typedef std::vector<std::string> Strs;
static std::shared_ptr<Obj> keep(Obj whole) { return std::make_shared<Obj>(std::move(whole)); }
template <class T> std::shared_ptr<T> hold(T t) { return std::make_shared<T>(std::move(t)); }
template <class T> std::shared_ptr<T> holdRef(T &t) { return std::make_shared<T>(std::move(t)); }
int main() {
    Obj w; w[4].i = 9; w[6].t = "six";
    std::shared_ptr<Obj> p = keep(w);
    Strs s; s.push_back("a"); s.push_back("bc");
    std::shared_ptr<Strs> q = hold(s), r = holdRef(s);
    std::string str("hello");
    std::shared_ptr<std::string> t = hold(str), u = holdRef(str);
    std::shared_ptr<std::pair<std::string, Strs> > pr = hold(std::make_pair(std::string("k"), *q));
    std::shared_ptr<double> d = hold(2.5);
    std::shared_ptr<std::shared_ptr<Strs> > pp = hold(q);
    std::printf("%d %lld %s %d %d %d %d %s %s %d %s %d %g %d %ld\n", (int)p->size(), (*p)[4].i, (*p)[6].t.c_str(), (int)w.size(), (int)q->size(), (int)r->size(), (int)s.size(), t->c_str(), u->c_str(), (int)str.size() * 0,
        pr->first.c_str(), (int)pr->second.size(), *d, (int)(*pp)->size(), q.use_count());
    return 0;
}
