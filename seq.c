#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

typedef struct {
    char *input;
    char *output;
    int M;
    int threshold;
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
Image *create_empty_image(int, int);
void free_image(Image*);
Image *convert_to_grayscale(Image*);
Image *apply_blur(Image*, int);
Image *apply_sharpen(Image*, Image*, int, double);

int main(int argc, char *argv[]) {
    Args args = read_args(argc, argv);

    //Read original image from a file
    //Apply a blur to the original image
    //Use the original and blurred image to apply a selective sharpening
    //Convert the sharpened image to grayscale
    Image *original = read_input(args.input);
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    Image *blurred = apply_blur(original, args.M);
    Image *sharpened = apply_sharpen(original, blurred, args.threshold, args.sharpen_factor);
    Image *grayscalled = convert_to_grayscale(sharpened);
    clock_gettime(CLOCK_MONOTONIC, &end);

    double elapsed = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;

    printf("%f\n", elapsed);

    save_image(args.output, grayscalled);

    free_image(original);
    free_image(grayscalled);
    free_image(blurred);
    free_image(sharpened);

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
    long threshold = strtol(argv[4], &endptr2, 10);
    double sharpen_factor = strtod(argv[5], &endptr3);    
    if (
        (*endptr1 != '\0' || *endptr2 != '\0' || *endptr3 != '\0') || //Check leftovers
        (endptr1 == argv[3] || endptr2 == argv[4] || endptr3 == argv[5]) || //Check nan
        (M > INT_MAX || M < 0 || threshold > 255 || threshold < 0) //Check int ranges
    ) {
        fprintf(stderr, "Invalid arguments\n");
        printf("Usage: ./seq input.ppm output.ppm blur_radius[int][>=0] limiar[int][0..255] sharper_factor[float]\n");
        exit(1);
    }
    args.M = (int)M;
    args.threshold = (int)threshold;
    args.sharpen_factor = sharpen_factor;
    return args;
}

//Read the next meaningful line from a P3 ppm file
//It skips empty lines and comments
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

    //Create image struct skeleton, blank image
    Image *image = create_empty_image(width, height);
    if (!image) {
        fclose(file);
        exit(1);
    }

    //Read the pixels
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
            //Normalize the pixel values to a 0-255 scale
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

void free_image(Image* image) {
    for (int i = 0; i < image->height; i++) {
        free(image->pixels[i]);
    }
    free(image->pixels);
    free(image);
}

Image *convert_to_grayscale(Image *original) {
    Image *grayscalled = create_empty_image(original->width, original->height);
    Pixel *original_pixel;
    int y;
    for (int i = 0; i < original->height; i++) {
        for (int j = 0; j < original->width; j++) {
            original_pixel = &original->pixels[i][j];
            y = round(0.299 * original_pixel->r + 0.587 * original_pixel->g + 0.114 * original_pixel->b);
            grayscalled->pixels[i][j].r = grayscalled->pixels[i][j].g = grayscalled->pixels[i][j].b = y;
        }
    }
    return grayscalled;
}

Image *apply_blur(Image *original, int M) {
    Image *blurred = create_empty_image(original->width, original->height);

    int r_pixel;
    Pixel *original_pixel;
    int r_sum, g_sum, b_sum;
    int pixels_used;
    for (int i = 0; i < original->height; i++) {
        for (int j = 0; j < original->width; j++) {
            original_pixel = &original->pixels[i][j];
            //Calculate variable blur radius based on the pixel values
            r_pixel = (original_pixel->r + original_pixel->g + original_pixel->b) % M + 1;
            r_sum = g_sum = b_sum = 0;
            pixels_used = 0;
            //Iterate around the pixel in a square of side (2 * r_pixel + 1)
            for (int k = i - r_pixel; k <= i + r_pixel; k++) {
                for (int l = j - r_pixel; l <= j + r_pixel; l++) {
                    //Ignore pixels outside the image range
                    if (k < 0 || k > original->height - 1 || l < 0 || l > original->width - 1) continue;
                    r_sum += original->pixels[k][l].r;
                    g_sum += original->pixels[k][l].g;
                    b_sum += original->pixels[k][l].b;
                    //Increment pixel count if the pixel is inside the valid range
                    pixels_used++;
                }
            }
            blurred->pixels[i][j].r = r_sum / (pixels_used);
            blurred->pixels[i][j].g = g_sum / (pixels_used);
            blurred->pixels[i][j].b = b_sum / (pixels_used);
        }
    }

    return blurred;
}

//Ensure a color stays within the 0-255 range
int clamp(int value, int min, int max) {
    if (value > max) return max;
    else if (value < min) return min;
    else return value;
}

Image *apply_sharpen(Image *original, Image *blurred, int threshold, double sharpen_factor) {
    Image *sharpened = create_empty_image(original->width, original->height);

    Pixel *original_pixel;
    Pixel *sharpened_pixel;
    Pixel *blurred_pixel;
    for (int i = 0; i < original->height; i++) {
        for (int j = 0; j < original->width; j++) {
            original_pixel = &original->pixels[i][j];
            blurred_pixel = &blurred->pixels[i][j];
            sharpened_pixel = &sharpened->pixels[i][j];
            if (original_pixel->r > threshold) { //Apply sharpening to pixels with a red channel over a threshold
                sharpened_pixel->r = clamp(original_pixel->r + sharpen_factor * (original_pixel->r - blurred_pixel->r), 0, 255);
                sharpened_pixel->g = clamp(original_pixel->g + sharpen_factor * (original_pixel->g - blurred_pixel->g), 0, 255);
                sharpened_pixel->b = clamp(original_pixel->b + sharpen_factor * (original_pixel->b - blurred_pixel->b), 0, 255);
            } else { //Use the pixel from the blurred image otherwise
                *sharpened_pixel = *blurred_pixel;
            }
        }
    }
    
    return sharpened;
}
