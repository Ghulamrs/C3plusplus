int main() {
    static int s = 3;
    auto f = [s]() { return s; };
    return f();
}
