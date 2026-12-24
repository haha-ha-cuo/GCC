int factorial(int n) {
    if (n <= 1) return 1;
    return n * factorial(n - 1);
}

void show(int n) {
    printf("%s = %d, 100%%\n", "result", n);
    return;
}

int main(void) {
    int a = 3, b = factorial(a);
    {
        int a = 0xFE;
        b = b + a % 2;
    }
    for (int i = 0; i < a; ++i) b++;
    int i = 2.5;
    printf("%f", i + 1e-2);
    show(b);
    return 0;
}
