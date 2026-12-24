// [class.dtor]/11: an array of static storage uses its elements' destructor, which is accessible or the program is ill-formed.
class Q { ~Q() {} public: int a; };
Q q[2];
int main() { return q[1].a; }
