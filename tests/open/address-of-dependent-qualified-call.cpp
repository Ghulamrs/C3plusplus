// [expr.unary.op]/3: `&R::instance()`, R a dependent class, is the address of what the call returns: the postfix call binds first and no
// pointer to member is formed. Refused here at the `(` ("expected ','"), in both modes; a reference bound to the call first is taken.
extern "C" int printf(const char *, ...);
template <class T> struct Only { T v; static Only &instance() { static Only one; return one; } static T read(Only *o) { return o->v; } };
template <class T> T through() {
    typedef Only<T> R;
    R::instance().v = 4;
    return R::read(&R::instance());
}
int main() {
    printf("%d\n", through<int>());
    return 0;
}
