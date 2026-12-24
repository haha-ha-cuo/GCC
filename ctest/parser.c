int main(void) {
    int limit, sum = 0;
    scanf("%d", &limit);

    for (int i = 0; i < limit; i++) {
        if (i % 2 == 0 && i != 0) {
            sum = sum + i * 2;
        } else {
            sum = sum + 1;
        }
    }

    while (sum > 100) {
        sum = sum - 10;
    }
    printf("%d\n", sum);
    return 0;
}
