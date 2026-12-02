#include "vmar_image/features3232.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#define SIDE 32u
#define PLANE (SIDE * SIDE)
#define PIXELS (3u * PLANE)
#define COLOR_DIM 22u
#define SPATIAL_DIM 10u
#define MAX_FEATURES (PIXELS + COLOR_DIM + SPATIAL_DIM)

static int layout_valid(vmar_image3232_layout layout) {
    return layout == VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR ||
           layout == VMAR_IMAGE3232_RGB_INTERLEAVED_ROW_MAJOR;
}

static int multiply_size(size_t a, size_t b, size_t *out) {
    if (a != 0 && b > SIZE_MAX / a) return 0;
    *out = a * b;
    return 1;
}

static int overlap(const void *a, size_t an, const void *b, size_t bn) {
    uintptr_t x = (uintptr_t)a, y = (uintptr_t)b;
    if (an > UINTPTR_MAX - x || bn > UINTPTR_MAX - y) return 1;
    return x < y + bn && y < x + an;
}

static double pixel(const double *data, vmar_image3232_layout layout,
                    size_t row, size_t col, size_t channel) {
    if (layout == VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR)
        return data[channel * PLANE + col * SIDE + row];
    return data[(row * SIDE + col) * 3u + channel];
}

static int valid_values(const double *data) {
    for (size_t i = 0; i < PIXELS; ++i)
        if (!isfinite(data[i]) || data[i] < 0.0 || data[i] > 1.0)
            return 0;
    return 1;
}

static void raw_pixels(const double *data, vmar_image3232_layout layout,
                       double *out) {
    if (layout == VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR) {
        memcpy(out, data, PIXELS * sizeof(double));
        return;
    }
    for (size_t c = 0; c < 3; ++c)
        for (size_t x = 0; x < SIDE; ++x)
            for (size_t y = 0; y < SIDE; ++y)
                out[c * PLANE + x * SIDE + y] = pixel(data, layout, y, x, c);
}

static void color_summary(const double *data, vmar_image3232_layout layout,
                          double out[COLOR_DIM]) {
    double sum[3] = {0, 0, 0}, minv[3] = {INFINITY, INFINITY, INFINITY};
    double maxv[3] = {-INFINITY, -INFINITY, -INFINITY};
    double relative[3] = {0, 0, 0}, variance[3] = {0, 0, 0};
    for (size_t x = 0; x < SIDE; ++x) {
        for (size_t y = 0; y < SIDE; ++y) {
            double rgb[3], denominator;
            for (size_t c = 0; c < 3; ++c) {
                rgb[c] = pixel(data, layout, y, x, c);
                sum[c] += rgb[c];
                if (rgb[c] < minv[c]) minv[c] = rgb[c];
                if (rgb[c] > maxv[c]) maxv[c] = rgb[c];
            }
            denominator = fmax(rgb[0] + rgb[1] + rgb[2], 1e-8);
            for (size_t c = 0; c < 3; ++c)
                relative[c] += rgb[c] / denominator;
        }
    }
    double means[3];
    for (size_t c = 0; c < 3; ++c) means[c] = sum[c] / (double)PLANE;
    for (size_t x = 0; x < SIDE; ++x)
        for (size_t y = 0; y < SIDE; ++y)
            for (size_t c = 0; c < 3; ++c) {
                double delta = pixel(data, layout, y, x, c) - means[c];
                variance[c] += delta * delta;
            }
    for (size_t c = 0; c < 3; ++c) {
        out[c] = means[c];
        out[c + 3u] = sqrt(variance[c] / (double)(PLANE - 1u));
        out[c + 6u] = minv[c];
        out[c + 9u] = maxv[c];
        out[c + 12u] = maxv[c] - minv[c];
    }
    out[15] = means[0] - means[1];
    out[16] = means[0] - means[2];
    out[17] = means[1] - means[2];
    out[18] = (means[0] + means[1] + means[2]) / 3.0;
    for (size_t c = 0; c < 3; ++c) out[19u + c] = relative[c] / (double)PLANE;
}

static void spatial_summary(const double *data, vmar_image3232_layout layout,
                            double out[SPATIAL_DIM]) {
    memset(out, 0, SPATIAL_DIM * sizeof(double));
    double count = 0, sum_x = 0, sum_y = 0, sum_x2 = 0, sum_y2 = 0;
    double quadrants[4] = {0, 0, 0, 0}, boundary = 0;
    for (size_t x = 0; x < SIDE; ++x) {
        for (size_t y = 0; y < SIDE; ++y) {
            double gray = (pixel(data, layout, y, x, 0) +
                           pixel(data, layout, y, x, 1) +
                           pixel(data, layout, y, x, 2)) / 3.0;
            if (gray >= 0.98) continue;
            double x1 = (double)(x + 1u), y1 = (double)(y + 1u);
            ++count;
            sum_x += x1;
            sum_y += y1;
            sum_x2 += x1 * x1;
            sum_y2 += y1 * y1;
            size_t quadrant = (y >= 16u ? 2u : 0u) + (x >= 16u ? 1u : 0u);
            ++quadrants[quadrant];
            if (x == 0 || y == 0 || x == SIDE - 1u || y == SIDE - 1u) ++boundary;
        }
    }
    if (count == 0.0) return;
    out[0] = (sum_x / count) / (double)SIDE;
    out[1] = (sum_y / count) / (double)SIDE;
    out[2] = count / (double)PLANE;
    for (size_t q = 0; q < 4; ++q) out[3u + q] = quadrants[q] / 256.0;
    if (count > 1.0) {
        double var_y = (sum_y2 - sum_y * sum_y / count) / (count - 1.0);
        double var_x = (sum_x2 - sum_x * sum_x / count) / (count - 1.0);
        out[7] = sqrt(fmax(var_y, 0.0)) / (double)SIDE;
        out[8] = sqrt(fmax(var_x, 0.0)) / (double)SIDE;
    }
    out[9] = boundary / (double)PLANE;
}

static void calculate(const double *pixels, vmar_image3232_layout layout,
                      vmar_image3232_representation representation, double *out) {
    switch (representation) {
        case VMAR_IMAGE3232_PIXELS_RAW:
            raw_pixels(pixels, layout, out);
            break;
        case VMAR_IMAGE3232_COLOR_SUMMARY:
            color_summary(pixels, layout, out);
            break;
        case VMAR_IMAGE3232_SPATIAL_SUMMARY:
            spatial_summary(pixels, layout, out);
            break;
        case VMAR_IMAGE3232_PIXELS_COLOR:
            raw_pixels(pixels, layout, out);
            color_summary(pixels, layout, out + PIXELS);
            break;
        case VMAR_IMAGE3232_MIXED:
            raw_pixels(pixels, layout, out);
            color_summary(pixels, layout, out + PIXELS);
            spatial_summary(pixels, layout, out + PIXELS + COLOR_DIM);
            break;
        default: break; /* representation is validated by public entry points */
    }
}

const char *vmar_image_status_string(vmar_image_status status) {
    switch (status) {
        case VMAR_IMAGE_OK: return "ok";
        case VMAR_IMAGE_ERR_ARGUMENT: return "invalid argument";
        case VMAR_IMAGE_ERR_DIMENSION: return "invalid dimension";
        case VMAR_IMAGE_ERR_CAPACITY: return "insufficient capacity or size overflow";
        case VMAR_IMAGE_ERR_NUMERIC: return "nonfinite or out-of-range pixel";
        case VMAR_IMAGE_ERR_LAYOUT: return "unsupported image layout";
        case VMAR_IMAGE_ERR_IO: return "input/output error";
        case VMAR_IMAGE_ERR_FORMAT: return "invalid PNG or manifest format";
        case VMAR_IMAGE_ERR_UNSUPPORTED: return "unsupported PNG encoding";
        case VMAR_IMAGE_ERR_ALLOC: return "allocation failure";
        case VMAR_IMAGE_ERR_INTEGRITY: return "integrity check failed";
        case VMAR_IMAGE_ERR_STATE: return "invalid visual experiment state";
        case VMAR_IMAGE_ERR_REVIEW: return "human review required for promotion";
        default: return "unknown status";
    }
}

const char *vmar_image3232_schema_id(vmar_image3232_representation representation) {
    switch (representation) {
        case VMAR_IMAGE3232_PIXELS_RAW: return "img3232_rgb01_rpixels3072_v1";
        case VMAR_IMAGE3232_COLOR_SUMMARY: return "img3232_rgb01_rcolor22_v1";
        case VMAR_IMAGE3232_SPATIAL_SUMMARY: return "img3232_rgb01_rspatial10_v1";
        case VMAR_IMAGE3232_PIXELS_COLOR: return "img3232_rgb01_rpixelscolor3094_v1";
        case VMAR_IMAGE3232_MIXED: return "img3232_rgb01_rmixed3104_v1";
        default: return NULL;
    }
}

vmar_image_status vmar_image3232_feature_dim(
    vmar_image3232_representation representation, size_t *out_dimension) {
    if (!out_dimension) return VMAR_IMAGE_ERR_ARGUMENT;
    size_t d;
    switch (representation) {
        case VMAR_IMAGE3232_PIXELS_RAW: d = PIXELS; break;
        case VMAR_IMAGE3232_COLOR_SUMMARY: d = COLOR_DIM; break;
        case VMAR_IMAGE3232_SPATIAL_SUMMARY: d = SPATIAL_DIM; break;
        case VMAR_IMAGE3232_PIXELS_COLOR: d = PIXELS + COLOR_DIM; break;
        case VMAR_IMAGE3232_MIXED: d = MAX_FEATURES; break;
        default: return VMAR_IMAGE_ERR_ARGUMENT;
    }
    *out_dimension = d;
    return VMAR_IMAGE_OK;
}

vmar_image_status vmar_image3232_extract(
    const vmar_image3232_view *image,
    vmar_image3232_representation representation,
    double *out_features, size_t feature_capacity_doubles) {
    size_t d;
    if (!image || image->struct_size != sizeof(*image) || !image->pixels ||
        !out_features) return VMAR_IMAGE_ERR_ARGUMENT;
    if (vmar_image3232_feature_dim(representation, &d) != VMAR_IMAGE_OK)
        return VMAR_IMAGE_ERR_ARGUMENT;
    if (image->pixel_count != PIXELS) return VMAR_IMAGE_ERR_DIMENSION;
    if (!layout_valid(image->layout)) return VMAR_IMAGE_ERR_LAYOUT;
    if (feature_capacity_doubles < d) return VMAR_IMAGE_ERR_CAPACITY;
    if (overlap(image->pixels, PIXELS * sizeof(double),
                out_features, d * sizeof(double))) return VMAR_IMAGE_ERR_ARGUMENT;
    if (!valid_values(image->pixels)) return VMAR_IMAGE_ERR_NUMERIC;
    double temp[MAX_FEATURES];
    calculate(image->pixels, image->layout, representation, temp);
    memcpy(out_features, temp, d * sizeof(double));
    return VMAR_IMAGE_OK;
}

vmar_image_status vmar_image3232_extract_batch(
    const vmar_image3232_batch_view *images,
    vmar_image3232_representation representation, double *out_features,
    size_t output_stride_doubles, size_t output_capacity_doubles) {
    size_t d, last_image, last_output, bytes_input, bytes_output;
    if (!images || images->struct_size != sizeof(*images) || !images->pixels ||
        !out_features || !images->sample_count) return VMAR_IMAGE_ERR_ARGUMENT;
    if (vmar_image3232_feature_dim(representation, &d) != VMAR_IMAGE_OK)
        return VMAR_IMAGE_ERR_ARGUMENT;
    if (!layout_valid(images->layout)) return VMAR_IMAGE_ERR_LAYOUT;
    if (images->image_stride_doubles < PIXELS || output_stride_doubles < d)
        return VMAR_IMAGE_ERR_DIMENSION;
    if (!multiply_size(images->sample_count - 1u, images->image_stride_doubles,
                       &last_image) || last_image > SIZE_MAX - PIXELS ||
        !multiply_size(images->sample_count - 1u, output_stride_doubles,
                       &last_output) || last_output > SIZE_MAX - d)
        return VMAR_IMAGE_ERR_CAPACITY;
    last_image += PIXELS;
    last_output += d;
    if (images->pixel_capacity_doubles < last_image ||
        output_capacity_doubles < last_output ||
        !multiply_size(last_image, sizeof(double), &bytes_input) ||
        !multiply_size(last_output, sizeof(double), &bytes_output))
        return VMAR_IMAGE_ERR_CAPACITY;
    if (overlap(images->pixels, bytes_input, out_features, bytes_output))
        return VMAR_IMAGE_ERR_ARGUMENT;
    /* Prevalidation gives all-or-nothing results if a later row is invalid. */
    for (size_t i = 0; i < images->sample_count; ++i)
        if (!valid_values(images->pixels + i * images->image_stride_doubles))
            return VMAR_IMAGE_ERR_NUMERIC;
    for (size_t i = 0; i < images->sample_count; ++i)
        calculate(images->pixels + i * images->image_stride_doubles, images->layout,
                  representation, out_features + i * output_stride_doubles);
    return VMAR_IMAGE_OK;
}

vmar_image_status vmar_image3232_rgb8_to_rplanar(
    const unsigned char *rgb_interleaved, size_t input_bytes,
    double *out_pixels, size_t output_capacity_doubles) {
    if (!rgb_interleaved || !out_pixels) return VMAR_IMAGE_ERR_ARGUMENT;
    if (input_bytes != PIXELS) return VMAR_IMAGE_ERR_DIMENSION;
    if (output_capacity_doubles < PIXELS) return VMAR_IMAGE_ERR_CAPACITY;
    if (overlap(rgb_interleaved, PIXELS, out_pixels, PIXELS * sizeof(double)))
        return VMAR_IMAGE_ERR_ARGUMENT;
    for (size_t c = 0; c < 3; ++c)
        for (size_t x = 0; x < SIDE; ++x)
            for (size_t y = 0; y < SIDE; ++y)
                out_pixels[c * PLANE + x * SIDE + y] =
                    (double)rgb_interleaved[(y * SIDE + x) * 3u + c] / 255.0;
    return VMAR_IMAGE_OK;
}
