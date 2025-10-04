#include <stdlib.h>
#include <stdio.h>

int main(int argc, char *argv[]) {
    int width = atoi(argv[1]);
    int height = atoi(argv[2]);
    char *output = argv[3];
    FILE *file = fopen(output, "w");
    if (!file) {
        fprintf(stderr, "oh, fuck off\n");
        exit(1);
    }

    fprintf(file, "P3\n");
    fprintf(file, "%d %d\n", width, height);
    fprintf(file, "255\n");

    for (int i = 0; i < height; i++) {
        for (int j = 0; j < width; j++) {
            fprintf(file, "%d %d %d\n", rand() % 256, rand() % 256, rand() % 256);
        }
    }

    fclose(file);
    return 0;
}
