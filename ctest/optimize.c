int simplify(int x) {
    int a = 2 + 3 * 4;
    int b = a - 4;
    int unused = x * 8;
    unused = 42;
    if (0) printf("unreachable");
    return (x + 0) * 1 + b + x * 0;
}

int main(void) {
    return simplify(5);
}
