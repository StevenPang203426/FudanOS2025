#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fcntl.h"
#define IN_NUMBER 1
#define OUT_NUMBER 0


char *seperators = " -\r\t\n./,";

int is_seperator(char c) {
    return strchr(seperators, c) != 0;
}
int is_number(char c) {
    return c >= '0' && c <= '9';
}

void process(char *buf, int n) {
    int status = 0;
    int number_index = 0;
    char number[100];

    for (int i = 0; i <= n; i++) {
        char c = buf[i];

        if (status) {
            if (i == n || (number > 0 && is_seperator(c))) {
                status = OUT_NUMBER;
                number[number_index] = '\0';
                
                int num = atoi(number);
                if (num % 6 == 0 || num % 5 == 0) {
                    printf("%d\n", num);
                }
            } else {
                number[number_index++] = c;
            }
        } else {
            if (is_number(c)) {
                status = IN_NUMBER;
                number_index = 0;
                number[number_index++] = c;
            }

        }

    }
}
int main(int argc, char *argv[]) {
    int fd;
    char buffer[1024];
    int n;

    if (argc != 2) {
        fprintf(2, "Usage: sixfive <filename>\n");
        exit(1);
    }
    fd = open(argv[1], O_RDONLY);
    if (fd < 0) {
        fprintf(2, "sixfive: cannot open %s\n", argv[1]);
        exit(1);
    }
    
    while ((n = read(fd, buffer, sizeof(buffer))) > 0) {
        process(buffer, n);
    }

    close(fd);
    exit(0);

}