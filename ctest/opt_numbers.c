int numbers(void) {
    int a = -7 / 3, b = -7 % 3;
    int c = (0x10 ^ 3) & 7;
    printf("%f", 1.5 + 0.5);
    return a + b + c + (1.5 > 1);
}

int overflow(void) {
    return 2147483647 + 1;
}

int divide(int x) {
    return x / (2 - 2);
}
