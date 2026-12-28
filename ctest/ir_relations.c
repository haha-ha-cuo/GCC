int compare(int a, int b) {
    int eq = a == b, ne = a != b;
    int lt = a < b, le = a <= 2.5;
    int gt = 3.5 > b, ge = a >= b;
    return !eq + ne + lt + le + gt + ge;
}
