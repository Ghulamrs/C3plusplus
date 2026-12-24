// [class.dtor]/11: an object of static storage uses its class's destructor, which is accessible or the program is ill-formed.
class Q { ~Q() {} public: int a; };
Q q;
int main() { return q.a; }
