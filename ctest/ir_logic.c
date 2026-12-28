int main(void) {
    int i = 0;
    int a = 0 && i++;
    int b = 1 || i++;
    return !i && (a != b || ++i);
}
