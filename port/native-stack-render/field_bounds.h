#pragma once
// Bounds are built from the actual submitted vertices, in model space.
struct FieldBounds {
    float lo[3], hi[3];
    unsigned scanned;

    void extend(const GuVertex *v, unsigned count, unsigned &budget) {
        while (scanned < count && budget) {
            const GuVertex &p = v[scanned];
            const float xyz[] = {p.x, p.y, p.z};
            for (int i = 0; i < 3; i++) {
                if (!scanned || xyz[i] < lo[i])
                    lo[i] = xyz[i];
                if (!scanned || xyz[i] > hi[i])
                    hi[i] = xyz[i];
            }
            ++scanned;
            --budget;
        }
    }

    // Maximize each clip half-space over the box. Use the final PSP
    // projection with extra margin and leave near/far clipping to the GE.
    bool outside(const float *m) const {
        for (int axis = 0; axis < 2; axis++)
            for (int sign = -1; sign <= 1; sign += 2) {
                float maximum = 1.05f * m[15] + sign * m[12 + axis];
                for (int i = 0; i < 3; i++) {
                    float coeff = 1.05f * m[4 * i + 3] + sign * m[4 * i + axis];
                    maximum += coeff * (coeff < 0 ? lo[i] : hi[i]);
                }
                if (maximum < -0.01f)
                    return true;
            }
        return false;
    }
};
