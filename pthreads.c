#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <pthread.h>
#include <time.h>

typedef struct {
    char *input;
    char *output;
    int M;
    int threshold;
    double sharpen_factor;
    int threads;
} Args;

typedef struct {
    int r, g, b;
} Pixel;

typedef struct {
    int width;
    int height;
    Pixel **pixels;
} Image;

//Define structs to hold the arguments for the functions dispatched to separate threads
typedef struct {
    Image* original;
    Image* modified;
    int start, end;
} GrayTask;

typedef struct {
    Image* original;
    Image* modified;
    int start, end, M;
} BlurTask;

typedef struct {
    Image* original;
    Image* blurred;
    Image* modified;
    int start, end, threshold;
    double sharpen_factor;
} SharpenTask;

Args read_args(int, char**);
Image *read_input(char*);
void save_image(char*, Image*);
Image *create_empty_image(int, int);
void free_image(Image*);
Image *convert_to_grayscale(Image*, int);
Image *apply_blur(Image*, int, int);
Image *apply_sharpen(Image*, Image*, int, double, int);

int main(int argc, char *argv[]) {
    Args args = read_args(argc, argv);

    Image *original = read_input(args.input);
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    Image *blurred = apply_blur(original, args.M, args.threads);
    Image *sharpened = apply_sharpen(original, blurred, args.threshold, args.sharpen_factor, args.threads);
    Image *grayscalled = convert_to_grayscale(sharpened, args.threads);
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
    //Receive an additional argument for the number of threads created
    if (argc < 7) {
        fprintf(stderr, "Invalid arguments\n");
        printf("Usage: ./seq input.ppm output.ppm blur_radius[int][>=0] limiar[int][0..255] sharper_factor[float] workers[int]\n");
        exit(1);
    }
    Args args;
    args.input = argv[1];
    args.output = argv[2];
    char *endptr1, *endptr2, *endptr3, *endptr4;
    long M = strtol(argv[3], &endptr1, 10);
    long threshold = strtol(argv[4], &endptr2, 10);
    double sharpen_factor = strtod(argv[5], &endptr3);    
    long threads = strtol(argv[6], &endptr4, 10);
    if (
        (*endptr1 != '\0' || *endptr2 != '\0' || *endptr3 != '\0' || *endptr4 != '\0') || //Check leftovers
        (endptr1 == argv[3] || endptr2 == argv[4] || endptr3 == argv[5] || endptr4 == argv[6]) || //Check nan
        (M > INT_MAX || M < 0 || threshold > 255 || threshold < 0 || threads < 1) //Check int ranges
    ) {
        fprintf(stderr, "Invalid arguments\n");
        printf("Usage: ./seq input.ppm output.ppm blur_radius[int][>=0] limiar[int][0..255] sharper_factor[float] workers[int]\n");
        exit(1);
    }
    args.M = (int)M;
    args.threshold = (int)threshold;
    args.sharpen_factor = sharpen_factor;
    args.threads = threads;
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

void *grayscale_worker(void* arg) {
    GrayTask *task = (GrayTask*)arg;
    Image *original = task->original;
    Image *grayscalled = task->modified;

    Pixel *original_pixel;
    Pixel *gray_pixel;
    int y;
    for (int i = task->start; i < task->end; i++) {
        for (int j = 0; j < original->width; j++) {
            original_pixel = &original->pixels[i][j];
            gray_pixel = &grayscalled->pixels[i][j];
            y = round(0.299 * original_pixel->r + 0.587 * original_pixel->g + 0.114 * original_pixel->b);
            gray_pixel->r = gray_pixel->g = gray_pixel->b = y;
        }
    }

    return NULL;
}

Image *convert_to_grayscale(Image *original, int threads) {
    Image *grayscalled = create_empty_image(original->width, original->height);

    pthread_t *workers = malloc(threads * sizeof(pthread_t));
    GrayTask *tasks = malloc(threads * sizeof(GrayTask));
    int rows_per_worker = original->height / threads;
    //Divide the image rows among threads
    for (int i = 0; i < threads; i++) {
        tasks[i].original = original;
        tasks[i].modified = grayscalled;
        tasks[i].start = i * rows_per_worker;
        tasks[i].end = tasks[i].start + rows_per_worker;
        //Assign remaining rows to the last thread
        if (i == threads - 1) {
            tasks[i].end = original->height;
        }
        pthread_create(&workers[i], NULL, grayscale_worker, &tasks[i]);
    }
    for (int i = 0; i < threads; i++) {
        pthread_join(workers[i], NULL);
    }
    
    free(workers);
    free(tasks);
    return grayscalled;
}

void *blur_worker(void* arg) {
    BlurTask *task = (BlurTask*)arg;
    Image *original = task->original;
    Image *blurred = task->modified;
    int r_pixel;
    Pixel *original_pixel;

    int r_sum, g_sum, b_sum;
    int pixels_used;
    for (int i = task->start; i < task->end; i++) {
        for (int j = 0; j < original->width; j++) {
            original_pixel = &original->pixels[i][j];
            r_pixel = (original_pixel->r + original_pixel->g + original_pixel->b) % task->M + 1;
            r_sum = g_sum = b_sum = 0;
            pixels_used = 0;
            for (int k = i - r_pixel; k <= i + r_pixel; k++) {
                for (int l = j - r_pixel; l <= j + r_pixel; l++) {
                    if (k < 0 || k > original->height - 1 || l < 0 || l > original->width - 1) continue;
                    r_sum += original->pixels[k][l].r;
                    g_sum += original->pixels[k][l].g;
                    b_sum += original->pixels[k][l].b;
                    pixels_used++;
                }
            }
            blurred->pixels[i][j].r = r_sum / (pixels_used);
            blurred->pixels[i][j].g = g_sum / (pixels_used);
            blurred->pixels[i][j].b = b_sum / (pixels_used);
        }
    }

    return NULL;
}

Image *apply_blur(Image *original, int M, int threads) {
    Image *blurred = create_empty_image(original->width, original->height);

    pthread_t *workers = malloc(threads * sizeof(pthread_t));
    BlurTask *tasks = malloc(threads * sizeof(BlurTask));
    int rows_per_worker = original->height / threads;
    //Divide the image rows among threads
    for (int i = 0; i < threads; i++) {
        tasks[i].original = original;
        tasks[i].modified = blurred;
        tasks[i].M = M;
        tasks[i].start = i * rows_per_worker;
        tasks[i].end = tasks[i].start + rows_per_worker;
        //Assign remaining rows to the last thread
        if (i == threads - 1) {
            tasks[i].end = original->height;
        }
        pthread_create(&workers[i], NULL, blur_worker, &tasks[i]);
    }
    for (int i = 0; i < threads; i++) {
        pthread_join(workers[i], NULL);
    }

    free(workers);
    free(tasks);
    return blurred;
}

int clamp(int value, int min, int max) {
    if (value > max) return max;
    else if (value < min) return min;
    else return value;
}

void *sharpen_worker(void *arg) {
    SharpenTask *task = (SharpenTask*)arg;
    Image* original = task->original;
    Image* sharpened = task->modified;
    Image* blurred = task->blurred;
    int threshold = task->threshold;
    double sharpen_factor = task->sharpen_factor;

    Pixel *original_pixel;
    Pixel *sharpened_pixel;
    Pixel *blurred_pixel;
    for (int i = 0; i < original->height; i++) {
        for (int j = 0; j < original->width; j++) {
            original_pixel = &original->pixels[i][j];
            blurred_pixel = &blurred->pixels[i][j];
            sharpened_pixel = &sharpened->pixels[i][j];
            if (original_pixel->r > threshold) {
                sharpened_pixel->r = clamp(original_pixel->r + sharpen_factor * (original_pixel->r - blurred_pixel->r), 0, 255);
                sharpened_pixel->g = clamp(original_pixel->g + sharpen_factor * (original_pixel->g - blurred_pixel->g), 0, 255);
                sharpened_pixel->b = clamp(original_pixel->b + sharpen_factor * (original_pixel->b - blurred_pixel->b), 0, 255);
            } else {
                *sharpened_pixel = *blurred_pixel;
            }
        }
    }
    
    return NULL;
}

Image *apply_sharpen(Image *original, Image *blurred, int threshold, double sharpen_factor, int threads) {
    Image *sharpened = create_empty_image(original->width, original->height);

    pthread_t *workers = malloc(threads * sizeof(pthread_t));
    SharpenTask *tasks = malloc(threads * sizeof(SharpenTask));
    int rows_per_worker = original->height / threads;
    //Divide the image rows among threads
    for (int i = 0; i < threads; i++) {
        tasks[i].original = original;
        tasks[i].modified = sharpened;
        tasks[i].blurred = blurred;
        tasks[i].start = i * rows_per_worker;
        tasks[i].end = tasks[i].start + rows_per_worker;
        tasks[i].threshold = threshold;
        tasks[i].sharpen_factor = sharpen_factor;
        //Assign remaining rows to the last thread
        if (i == threads - 1) {
            tasks[i].end = original->height;
        }
        pthread_create(&workers[i], NULL, sharpen_worker, &tasks[i]);
    }
    for (int i = 0; i < threads; i++) {
        pthread_join(workers[i], NULL);
    }

    free(workers);
    free(tasks);
    
    return sharpened;
}
