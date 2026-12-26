#pragma once

// The renderer transforms both the light and normal by M, so their dot
// product depends on M*M^T. A common camera rotation preserves that product.
// Allow a small rounding difference from the DS 20.12 matrix arithmetic.
template <typename T>
static inline bool SameLightingTransform(const T (&a)[3][3], const T (&b)[3][3]) {
    // Model scale multiplies both transformed vectors. Measure the
    // rounding allowance relative to their squared length.
    float lengths[3];
    for (int i = 0; i < 3; ++i) {
        for (int j = i; j >= 0; --j) {
            float x = 0, y = 0;
            for (int k = 0; k < 3; ++k) {
                x += float(a[i][k]) * float(a[j][k]);
                y += float(b[i][k]) * float(b[j][k]);
            }
            // Use the smaller row norm so a stretched axis cannot mask
            // a change to a smaller one. Compare against the cached matrix.
            if (i == j)
                lengths[i] = x;
            const float scale = lengths[i] < lengths[j] ? lengths[i] : lengths[j];
            const float tolerance = scale * (12.0f / 4096.0f);
            if (x - y > tolerance || y - x > tolerance)
                return false;
        }
    }
    return true;
}
