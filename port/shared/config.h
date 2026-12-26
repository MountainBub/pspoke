#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Shared by C services and the C++ renderer. Each subsystem reads this
// on initialization. Game-specific settings are applied by their callers.
typedef struct {
    int display, single, sharpness, keyboard, animations;
    int pcm, wireless, tradeAnimation, wideField;
} PSPokeConfig;

static inline PSPokeConfig PSPokeReadConfig(FILE *file, int singleDefault) {
    PSPokeConfig cfg = {0, singleDefault, 35, 0, 1, 1, 1, 1, 0};
#ifdef PSPOKE_FULLDEX
    // A missing or partial config must behave like a fresh installation.
    cfg.single = cfg.wideField = 1;
    cfg.display = 4; // area
#endif
    char line[96];
    while (file && fgets(line, sizeof line, file)) {
        line[strcspn(line, "\r\n")] = 0;
        char *value = strchr(line, '=');
        if (!value)
            continue;
        *value++ = 0;
        if (!strcmp(line, "display")) {
            cfg.display = !strcmp(value, "bilinear")  ? 1
                          : !strcmp(value, "integer") ? 2
                          : !strcmp(value, "dswide")  ? 3
                          : !strcmp(value, "area")    ? 4
                                                      : 0;
        } else if (!strcmp(line, "layout")) {
            cfg.wideField = !strcmp(value, "fulldex") || !strcmp(value, "wide");
            cfg.single = !strcmp(value, "single") || cfg.wideField;
        } else if (!strcmp(line, "sharpness")) {
            char *end;
            long v = strtol(value, &end, 10);
            if (end != value && !*end && v >= 0 && v <= 100)
                cfg.sharpness = (int)v;
        } else if (!strcmp(line, "keyboard")) {
            cfg.keyboard = !strcmp(value, "psp") ? 1 : !strcmp(value, "software") ? 2 : 0;
        } else if (!strcmp(line, "audio")) {
            if (!strcmp(value, "sas"))
                cfg.pcm = 0;
            if (!strcmp(value, "pcm"))
                cfg.pcm = 1;
        } else if (!strcmp(line, "adhoc")) {
            if (!strcmp(value, "off"))
                cfg.wireless = 0;
            if (!strcmp(value, "on"))
                cfg.wireless = 1;
            if (!strcmp(value, "local1"))
                cfg.wireless = 2;
            if (!strcmp(value, "local2"))
                cfg.wireless = 3;
        } else if (!strcmp(line, "pokemon_animations"))
            cfg.animations = strcmp(value, "off") != 0;
        else if (!strcmp(line, "trade_animation"))
            cfg.tradeAnimation = strcmp(value, "off") != 0;
    }
    return cfg;
}

static inline PSPokeConfig PSPokeLoadConfig(int singleDefault) {
    FILE *file = fopen("pspoke.cfg", "r");
    PSPokeConfig cfg = PSPokeReadConfig(file, singleDefault);
    if (file)
        fclose(file);
    return cfg;
}
