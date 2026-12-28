int compute(int n) {
    int offset;
    if (n) offset = 2;
    else offset = 1 + 1;

    int x = 1;
    if (n < 0) x = 3;
    while (n > 0) {
        x = x + n;
        --n;
    }
    return x + offset;
}
