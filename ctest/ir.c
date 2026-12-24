int main(void) {
    int a = 2, b = 3;
    int c = a + b * 4;
    {
        int a = 5;
        c = c - a;
    }
    int result;
    result = a + c;
    return result;
}
