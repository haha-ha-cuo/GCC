int t1 = 8;

int compute(int n) {
    int a, b;
    a = b = -(t1 / 2) % 3;
    int c = (a++ ^ ++b) & n;
    return c + 0.5;
}
