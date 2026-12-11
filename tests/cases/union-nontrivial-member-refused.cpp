// [class.union]/2 (C++11's unrestricted union): a member with a non-trivial default constructor deletes the
// union's, so `U u;` is ill-formed - clang: "call to implicitly-deleted default constructor of 'U'".
struct In { int x; In(); };
In::In() : x(3) {}
union U { In in; int i; };
int main() { U u; return u.i; }
