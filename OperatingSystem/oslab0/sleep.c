#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(2, "Usage: sleep <seconds>\n");
        exit(1);
    }
    int ticks = atoi(argv[1]);
    if (ticks < 0) {
        fprintf(2, "Error: seconds must be non-negative\n");
        exit(1);
    }
    printf("(nothing happens for a little while...)\n");
    pause(ticks);

    exit(0);
 }