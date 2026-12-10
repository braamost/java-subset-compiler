class Sample {
    public int value;

    public int compute() {
        int x;
        x = 2 + 3 * 4;
        if (x >= 5 && x != 8) {
            x = x % 3;
        } else {
            x = x | 1;
        }
        while (x > 0) {
            x = x - 1;
        }
    }
}
