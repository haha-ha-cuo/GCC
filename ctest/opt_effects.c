int g;

int change(void) {
    g = 9;
    return 42;
}

int main(void) {
    g = 2;
    int x = 1;
    scanf("%d", &x);
    int unused = change();
    if (0 && change()) return 0;
    printf("%d %d", g, x);
    return g + x;
}
