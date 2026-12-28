int main(void) {
    int total = 0;
    for (int i = 0; i < 4; ++i) {
        if (i == 1) continue;
        int j = 0;
        for (;;) {
            ++j;
            if (j == 2) continue;
            if (j > 3) break;
            total = total + i;
        }
        if (i == 2) break;
    }
    return total;
}
