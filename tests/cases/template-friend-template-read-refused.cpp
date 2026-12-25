// The read of a function template's definition has that template's grant alone: another template of its name, with another
// signature, names Plain's private member and is refused. clang: "'secret_' is a private member of 'Plain'".
class Plain {
    int secret_;
    template <class U> friend U reveal(const Plain &p, U scale);

public:
    explicit Plain(int s);
};
Plain::Plain(int s) : secret_(s) {}
template <class U>
U reveal(const Plain &p, U scale) { return p.secret_ * scale; }
template <class U>
U reveal(const Plain &p, U scale, U more) { return p.secret_ * scale + more; }
int main() {
    Plain p(7);
    return reveal(p, 3) + reveal(p, 3, 1);
}
