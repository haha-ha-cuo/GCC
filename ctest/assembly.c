int calls;
int bias = 1 + 2;

int factorial(int n) {
    ++calls;
    if (n <= 1) return 1;
    return n * factorial(n - 1);
}

int sum6(int a, int b, int c, int d, int e, int f) {
    return a + b + c + d + e + f;
}

int main(void) {
    int n;
    if (scanf("%d", &n) != 1 || n < 0 || n > 12) return 1;
    int result = factorial(n);
    int sum = sum6(n, 2, bias, 4, 5, 6);
    printf("n=%d factorial=%d calls=%d sum=%d half=%f\n",
           n, result, calls, sum, n / 2.0);
    return 0;
}
