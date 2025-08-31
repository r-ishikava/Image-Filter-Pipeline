#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    int r, g, b;
} Pixel;

typedef struct {
    int width;
    int height;
    Pixel **pixels;
} Image;

Image *read_input(char*);
Image *create_empty_image(int, int);
void free_image(Image*);
void compare_images(Image*, Image*, unsigned long*, double*);

int main(int argc, char *argv[]) {
    Image *img1 = read_input(argv[1]);
    Image *img2 = read_input(argv[2]);
    if (img1->width != img2->width || img1->height != img2->height) {
        fprintf(stderr, "Incompatible size images\n");
        exit(1);
    }

    unsigned long pixel_count;
    double mse;
    compare_images(img1, img2, &pixel_count, &mse);

    printf("The images differ in %ld pixels with a MSE of %f\n", pixel_count, mse / (double)(img1->width * img1->height));

    return 0;
}

void compare_images(Image *img1, Image *img2, unsigned long *pixel_count, double *mse) {
    *pixel_count = 0;
    double mse_r, mse_g, mse_b;
    for (int i = 0; i < img1->height; i++) {
        for (int j = 0; j < img1->width; j++) {
            mse_r = pow(img1->pixels[i][j].r - img2->pixels[i][j].r, 2);
            mse_g = pow(img1->pixels[i][j].g - img2->pixels[i][j].g, 2);
            mse_b = pow(img1->pixels[i][j].b - img2->pixels[i][j].b, 2);
            if (mse_r || mse_g || mse_b) (*pixel_count)++;
            *mse += (mse_r + mse_g + mse_b) / 3;
        }
    }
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

Image *create_empty_image(int width, int height) {
    Image *image = malloc(sizeof(Image));
    image->width = width;
    image->height = height;
    image->pixels = malloc(height * sizeof(Pixel*));
    if (!image->pixels) {
        fprintf(stderr, "Failed to allocate memory for image height component\n");
        return NULL;
    }
    for (int i = 0; i < image->height; i++) {
        image->pixels[i] = malloc(image->width * sizeof(Pixel));
        if (!image->pixels[i]) {
            fprintf(stderr, "Failed to allocate memory for image width component\n");
            return NULL;
        }
    }
    return image;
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

    //Read width and height
    line = next_line(file);
    if (!line) {
        fprintf(stderr, "Failed to read image dimensions\n");
        free(line);
        fclose(file);
        exit(1);
    }
    int width, height;
    if (sscanf(line, "%d %d", &width, &height) != 2) {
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

    Image *image = create_empty_image(width, height);
    if (!image) {
        fclose(file);
        exit(1);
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

void free_image(Image* image) {
    for (int i = 0; i < image->height; i++) {
        free(image->pixels[i]);
    }
    free(image->pixels);
    free(image);
}
