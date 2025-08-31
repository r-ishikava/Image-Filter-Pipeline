#include <ctime>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <cuda.h>

#define DIMX 32
#define DIMY 32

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
    Pixel *pixels;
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
    for (int i = 0; i < image->height * image->width; i++) {
        line = next_line(file);
        Pixel *pixel = &image->pixels[i];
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
    for (int i = 0; i < image->height * image->width; i++) {
        pixel = &image->pixels[i];
        fprintf(output, "%d %d %d\n", pixel->r, pixel->g, pixel->b);
    }

    fclose(output);
}

Image *create_empty_image(int width, int height) {
    Image *image = (Image*)malloc(sizeof(Image));
    image->width = width;
    image->height = height;
    //Allocate pixels contiguously for easier memory management
    image->pixels = (Pixel*)malloc(height * width * sizeof(Pixel));
    if (!image->pixels) {
        fprintf(stderr, "Failed to allocate memory for image height component\n");
        return NULL;
    }
    return image;
}

void free_image(Image* image) {
    free(image->pixels);
    free(image);
}

//Move image to device considering pitch
void copy_image_to_device(Image* image, size_t pitch, Pixel* data) {
    size_t host_pitch = image->width * sizeof(Pixel);
    cudaMemcpy2D(data, pitch, image->pixels, host_pitch, host_pitch, image->height, cudaMemcpyHostToDevice);
}

//Move image back to host considering pitch
void copy_image_to_host(Image* image, size_t pitch, Pixel* data) {
    size_t host_pitch = image->width * sizeof(Pixel);
    cudaMemcpy2D(image->pixels, host_pitch, data, pitch, host_pitch, image->height, cudaMemcpyDeviceToHost);
}

__global__ void grayscale_kernel(Pixel *original, Pixel *modified, size_t pitch, int width, int height) {
    //Calculate the global 2D coordinates
    long long idx = blockIdx.x * blockDim.x + threadIdx.x;
    long long idy = blockIdx.y * blockDim.y + threadIdx.y;

    //Ensure the thread is withing the image dimensions
    if (idx < width && idy < height) {
        //Calculate the address of the desired row
        Pixel *original_row = (Pixel*)((char*)original + idy * pitch);
        Pixel *modified_row = (Pixel*)((char*)modified + idy * pitch);

        Pixel original_pixel = original_row[idx];

        unsigned char y = round(
            0.299f * original_pixel.r +
            0.587f * original_pixel.g +
            0.114f * original_pixel.b
        );

        modified_row[idx].r = y;
        modified_row[idx].g = y;
        modified_row[idx].b = y;
    }
}

Image *convert_to_grayscale(Image *original) {
    Image *grayscalled = create_empty_image(original->width, original->height);

    dim3 threads_per_block(DIMX, DIMY);
    //Calculate the grid dimensions
    //Use additional blocks for full image coverage
    dim3 block_count(
        (original->width + threads_per_block.x - 1) / threads_per_block.x,
        (original->height + threads_per_block.y - 1) / threads_per_block.y
    );

    size_t width_bytes = original->width * sizeof(Pixel);
    size_t pitch;

    //Pointers to the image data on the GPU
    Pixel *d_original, *d_modified;
    cudaMallocPitch(&d_original, &pitch, width_bytes, original->height);
    cudaMallocPitch(&d_modified, &pitch, width_bytes, original->height);

    copy_image_to_device(original, pitch, d_original);

    grayscale_kernel<<<block_count, threads_per_block>>>(d_original, d_modified, pitch, original->width, original->height);

    copy_image_to_host(grayscalled, pitch, d_modified);

    cudaFree(d_original);
    cudaFree(d_modified);

    return grayscalled;
}

__global__ void blur_kernel(Pixel *original, Pixel *modified, size_t pitch, int width, int height, int M) {
    long long idx = blockIdx.x * blockDim.x + threadIdx.x;
    long long idy = blockIdx.y * blockDim.y + threadIdx.y;

    if (idx < width && idy < height) {
        Pixel *original_row = (Pixel*)((char*)original + idy * pitch);
        Pixel *modified_row = (Pixel*)((char*)modified + idy * pitch);

        Pixel original_pixel = original_row[idx];

        int r_pixel = (original_pixel.r + original_pixel.g + original_pixel.b) % M + 1;
        int r_sum = 0, g_sum = 0, b_sum = 0;
        int pixels_used = 0;

        for (int k = idx - r_pixel; k <= idx + r_pixel; k++) {
            for (int l = idy - r_pixel; l <= idy + r_pixel; l++) {
                //Check if the neighbor pixel (k, l) is within the image
                //The multiplier will be 1 if inside, 0 otherwise
                int multiplier = (k >= 0 && k < width && l >= 0 && l < height);
                //Clamp k and l to avoid illegal memory accesses
                int clamp_l = max(0, min(l, height - 1));
                int clamp_k = max(0, min(k, width - 1));
                Pixel *neighbor = (Pixel*)((char*)original + clamp_l * pitch);
                //Sum pixels values, sums 0 if multiplier is 0
                r_sum += multiplier * neighbor[clamp_k].r;
                g_sum += multiplier * neighbor[clamp_k].g;
                b_sum += multiplier * neighbor[clamp_k].b;
                //Increased number of pixels used if a valid pixel was used
                pixels_used += multiplier;
            }
        }

        modified_row[idx].r = r_sum / (pixels_used);
        modified_row[idx].g = g_sum / (pixels_used);
        modified_row[idx].b = b_sum / (pixels_used);
    }
}

Image *apply_blur(Image *original, int M) {
    Image *blurred = create_empty_image(original->width, original->height);

    dim3 threads_per_block(DIMX, DIMY);
    dim3 block_count(
        (original->width + threads_per_block.x - 1) / threads_per_block.x,
        (original->height + threads_per_block.y - 1) / threads_per_block.y
    );

    size_t width_bytes = original->width * sizeof(Pixel);
    size_t pitch;

    Pixel *d_original, *d_modified;
    cudaMallocPitch(&d_original, &pitch, width_bytes, original->height);
    cudaMallocPitch(&d_modified, &pitch, width_bytes, original->height);

    copy_image_to_device(original, pitch, d_original);

    blur_kernel<<<block_count, threads_per_block>>>(d_original, d_modified, pitch, original->width, original->height, M);

    copy_image_to_host(blurred, pitch, d_modified);

    cudaFree(d_original);
    cudaFree(d_modified);

    return blurred;
}

__global__ void sharpen_kernel(Pixel *original, Pixel *modified, Pixel *blurred, size_t pitch, int width, int height, int threshold, double sharpen_factor) {
    long long idx = blockIdx.x * blockDim.x + threadIdx.x;
    long long idy = blockIdx.y * blockDim.y + threadIdx.y;

    int threshold_flag;
    if (idx < width && idy < height) {
        Pixel *original_row = (Pixel*)((char*)original + idy * pitch);
        Pixel *modified_row = (Pixel*)((char*)modified + idy * pitch);
        Pixel *blurred_row = (Pixel*)((char*)blurred + idy * pitch);

        Pixel original_pixel = original_row[idx];
        Pixel blurred_pixel = blurred_row[idx];
        
        //True if the original pixel red channel has a value greater than the threshold
        threshold_flag = (original_pixel.r > threshold);
        
        //Calculate (original + factor * (original - blurred)) per channel and clamp to 0..255
        modified_row[idx].r = max(min((int)(original_pixel.r + sharpen_factor * (original_pixel.r - blurred_pixel.r)), 255), 0);
        modified_row[idx].g = max(min((int)(original_pixel.g + sharpen_factor * (original_pixel.g - blurred_pixel.g)), 255), 0);
        modified_row[idx].b = max(min((int)(original_pixel.b + sharpen_factor * (original_pixel.b - blurred_pixel.b)), 255), 0);

        //Assign the previous calculated modified_row if threshold_flag is true; otherwise use the blurred pixel values
        modified_row[idx].r = threshold_flag * modified_row[idx].r + !threshold_flag * blurred_pixel.r;
        modified_row[idx].g = threshold_flag * modified_row[idx].g + !threshold_flag * blurred_pixel.g;
        modified_row[idx].b = threshold_flag * modified_row[idx].b + !threshold_flag * blurred_pixel.b;
    }
}

Image *apply_sharpen(Image *original, Image *blurred, int threshold, double sharpen_factor) {
    Image *sharpened = create_empty_image(original->width, original->height);

    dim3 threads_per_block(DIMX, DIMY);
    dim3 block_count(
        (original->width + threads_per_block.x - 1) / threads_per_block.x,
        (original->height + threads_per_block.y - 1) / threads_per_block.y
    );

    size_t width_bytes = original->width * sizeof(Pixel);
    size_t pitch;

    Pixel *d_original, *d_modified, *d_blurred;
    cudaMallocPitch(&d_original, &pitch, width_bytes, original->height);
    cudaMallocPitch(&d_modified, &pitch, width_bytes, original->height);
    cudaMallocPitch(&d_blurred, &pitch, width_bytes, original->height);

    copy_image_to_device(original, pitch, d_original);
    copy_image_to_device(blurred, pitch, d_blurred);

    sharpen_kernel<<<block_count, threads_per_block>>>(d_original, d_modified, d_blurred, pitch, original->width, original->height, threshold, sharpen_factor);

    copy_image_to_host(sharpened, pitch, d_modified);

    cudaFree(d_original);
    cudaFree(d_modified);
    cudaFree(d_blurred);
    
    return sharpened;
}
