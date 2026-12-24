int main(void) {
    int a = b + 1, b = 2; // error: undeclared variable 'b'
    {
        int local = a;
    }
    local = 5; // error: undeclared variable 'local'
    for (int i = 0; i < b; i++) a = a + i;
    i++; // error: undeclared variable 'i'
    missing(a); // error: undeclared function 'missing'
    return x * 3 + a; // error: undeclared variable 'x'
}
