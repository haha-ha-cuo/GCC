void output(int n) {
    return n; // error: void function 'output' cannot return a value
}

int bad(void x) { // error: 'x' cannot have type void
    return; // error: function 'bad' must return a value
}

int main(void) {
    void item; // error: 'item' cannot have type void
    int a = "abc"; // error: initialization of 'a': expected int, got string
    a = output(1); // error: assignment to 'a': expected int, got void
    a = 1.5 % 2; // error: operator '%' requires int operands, got double and int
    (a + 1)++; // error: operator '++' requires an int variable
    if (output(1)) a++; // error: If condition: expected int, got void
    output(); // error: 'output' expects 1 argument(s), got 0
    output(&a); // error: argument 1 of 'output': expected int, got int*
    a(); // error: 'a' is not a function
    scanf("%d", a); // error: scanf '%d' expects int*, got int
    printf("%d", 1.5); // error: printf '%d' expects int, got double
    return "bad"; // error: return from 'main': expected int, got string
}
