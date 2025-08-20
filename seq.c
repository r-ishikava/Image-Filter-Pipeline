#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct {
    char *input;
    char *output;
    int M;
    int limiar;
    double sharpen_factor;
} Args;

typedef struct {
    int r, g, b;
} Pixel;

typedef struct {
    int width;
    int height;
    Pixel **pixels;
} Image;

Args read_args(int, char**);
Image *read_input(char*);
void save_image(char*, Image*);

int main(int argc, char *argv[]) {
    Args args = read_args(argc, argv);
    printf("%s %s %d %d %f\n", args.input, args.output, args.M, args.limiar, args.sharpen_factor);

    Image *original = read_input(args.input);

    save_image(args.output, original);

    return 0;
}

Args read_args(int argc, char *argv[]) {
    //Begone warning
    if (argc < 6) {
        fprintf(stderr, "Invalid arguments\n");
        printf("Usage: ./seq input.ppm output.ppm blur_radius[int][>=0] limiar[int][0..255] sharper_factor[float]\n");
        exit(1);
    }
    Args args;
    args.input = argv[1];
    args.output = argv[2];
    char *endptr1, *endptr2, *endptr3;
    long M = strtol(argv[3], &endptr1, 10);
    long limiar = strtol(argv[4], &endptr2, 10);
    double sharpen_factor = strtod(argv[5], &endptr3);    
    if (
        (*endptr1 != '\0' || *endptr2 != '\0' || *endptr3 != '\0') || //Check leftovers
        (endptr1 == argv[3] || endptr2 == argv[4] || endptr3 == argv[5]) || //Check nan
        (M > INT_MAX || M < 0 || limiar > 255 || limiar < 0) //Check int ranges
    ) {
        fprintf(stderr, "Invalid arguments\n");
        printf("Usage: ./seq input.ppm output.ppm blur_radius[int][>=0] limiar[int][0..255] sharper_factor[float]\n");
        exit(1);
    }
    args.M = (int)M;
    args.limiar = (int)limiar;
    args.sharpen_factor = sharpen_factor;
    return args;
}

char *next_line(FILE *file) {
    char *line = NULL;
    size_t len = 0;
    ssize_t nread;

    while ((nread = getline(&line, &len, file)) != -1) {
        if (line[nread - 1] == '\n') line[nread - 1] = '\0';
        if (line[0] == '#' || line[0] == '\0') {
            free(line);
            line = NULL;
            continue;
        }
        return line;
    }

    return NULL;
}

Image *read_input(char *path) {
    FILE *file = fopen(path, "r");
    if (!file) {
        perror("Failed to open file");
        exit(1);
    }

    //Check file specification
    char *line = next_line(file);
    if (!line || strcmp(line, "P3") != 0) {
        fprintf(stderr, "File is not in P3 PPM format\n");
        free(line);
        fclose(file);
        exit(1);
    }
    free(line);

    Image *image = malloc(sizeof(Image));

    //Read width and height
    line = next_line(file);
    if (!line) {
        fprintf(stderr, "Failed to read image dimensions\n");
        free(line);
        fclose(file);
        exit(1);
    }
    if (sscanf(line, "%d %d", &image->width, &image->height) != 2) {
        fprintf(stderr, "Invalid dimensions\n");
        free(line);
        fclose(file);
        exit(1);
    }
    free(line);

    //Read max value
    int max_value;
    line = next_line(file);
    if (!line) {
        fprintf(stderr, "Failed to read max color value\n");
        free(line);
        fclose(file);
        exit(1);
    }
    if (sscanf(line, "%d", &max_value) != 1) {
        fprintf(stderr, "Invalid color max value\n");
        free(line);
        fclose(file);
        exit(1);
    }
    free(line);

    image->pixels = malloc(image->height * sizeof(Pixel*));
    if (!image->pixels) {
        fprintf(stderr, "Failed to allocate memory for image height\n");
        fclose(file);
        exit(1);
    }
    for (int i = 0; i < image->height; i++) {
        image->pixels[i] = malloc(image->width * sizeof(Pixel));
        if (!image->pixels[i]) {
            fprintf(stderr, "Failed to allocate memory for image width\n");
            fclose(file);
            exit(1);
        }
    }

    int r, g, b;
    for (int i = 0; i < image->height; i++) {
        for (int j = 0; j < image->width; j++) {
            line = next_line(file);
            Pixel *pixel = &image->pixels[i][j];
            if (sscanf(line, "%d %d %d", &r, &g, &b) != 3) {
                fprintf(stderr, "Failed to read pixel data\n");
                fclose(file);
                exit(1);
            }
            pixel->r = (int)round((double)r / max_value * 255);
            pixel->g = (int)round((double)g / max_value * 255);
            pixel->b = (int)round((double)b / max_value * 255);
            free(line);
        }
    }

    fclose(file);
    return image;
}

void save_image(char *path, Image *image) {
    FILE *output = fopen(path, "w");
    if (!output) {
        fprintf(stderr, "Failed to write output file\n");
        exit(1);
    }

    fprintf(output, "P3\n");
    fprintf(output, "%d %d\n", image->width, image->height);
    fprintf(output, "255\n");
    Pixel *pixel;
    for (int i = 0; i < image->height; i++) {
        for (int j = 0; j < image->width; j++) {
            pixel = &image->pixels[i][j];
            fprintf(output, "%d %d %d\n", pixel->r, pixel->g, pixel->b);
        }
    }

    fclose(output);
}
