int main(void) {
    int sum = 0;
    for (int i = 0; i < 5; ++i) {
        if (i != 0 && i % 2 == 0) {
            sum = sum + i;
        } else {
            sum = sum + 1;
        }
    }
    while (sum > 6) {
        sum = sum - 2;
        if (sum == 7) continue;
        --sum;
    }
    do {
        ++sum;
        if (sum == 5) continue;
        sum = sum + 2;
    } while (sum < 5);
    return sum;
}
