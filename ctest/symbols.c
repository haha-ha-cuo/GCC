int total;

int accumulate(int limit) {
    int sum = 0, step = 1;
    {
        int limit = 2;
        sum = sum + limit;
    }
    for (int i = 0; i < limit; i++) {
        int value = i * step;
        sum = sum + value;
    }
    int i = sum;
    total = total + i;
    return total;
}
