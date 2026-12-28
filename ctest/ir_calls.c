int x = 2;

int change(void) {
    x = 5;
    return x;
}

int pair(int a, int b) {
    return a * 10 + b;
}

int factorial(int n) {
    if (n <= 1) return 1;
    return n * factorial(n - 1);
}

void show(int value) {
    printf("%d\n", value);
    return;
}

int main(void) {
    int a = pair(x, change());
    int b = pair(factorial(3), pair(1.5, 2));
    show(a + b);
    return a + b;
}
