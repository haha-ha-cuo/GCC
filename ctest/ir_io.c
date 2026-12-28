int add(int a, int b) {
    return a + b;
}

int main(void) {
    int x, y;
    if (scanf("%d %i", &x, &y) != 2) return 1;
    printf("%s = %d\n", "sum", add(x, y));
    return printf("%c %f%%\n", 65, 0.5);
}
