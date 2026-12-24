// Accepted in both modes, templates or none: a braced constructor argument that narrows where the parameter is a reference to
// const arithmetic ([dcl.init.list]/3 through [over.best.ics]); by value it is refused. cx-mend10.
struct Q { int v; Q(const int &x) : v(x) {} };
int main() { double d = 6; Q q{d}; return q.v; }
