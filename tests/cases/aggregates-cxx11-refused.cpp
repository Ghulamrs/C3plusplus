struct S {
    int a = 1;
    int b;
};

int main() {
    S s{2, 3};
    return s.a + s.b;
}
