int main(void) {
    break; // error: 'break' outside a loop
    while (1) {
        if (1) break;
        continue;
    }
    if (1) continue; // error: 'continue' outside a loop
    return 0;
}
